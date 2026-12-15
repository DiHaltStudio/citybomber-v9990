"""Build the original diagnostic patterns and maps used by the prototype."""
import math
import sys
from pathlib import Path

OUT = Path(sys.argv[1])
OUT.mkdir(parents=True, exist_ok=True)
GLYPHS = {
    ":": (0, 4, 0, 4, 0), ".": (0, 0, 0, 0, 4),
    "0": (14, 17, 17, 17, 14), "1": (4, 12, 4, 4, 14),
    "2": (14, 17, 2, 4, 31), "3": (30, 1, 14, 1, 30),
    "4": (2, 6, 10, 31, 2), "5": (31, 16, 30, 1, 30),
    "6": (14, 16, 30, 17, 14), "7": (31, 1, 2, 4, 4),
    "8": (14, 17, 14, 17, 14), "9": (14, 17, 15, 1, 14),
    "D": (30, 17, 17, 17, 30), "F": (31, 16, 30, 16, 16),
    "M": (17, 27, 21, 17, 17), "Q": (14, 17, 17, 19, 15),
    "U": (17, 17, 17, 17, 14),
    "B": (30, 17, 30, 17, 30),
    "A": (14, 17, 31, 17, 17), "C": (15, 16, 16, 16, 15),
    "E": (31, 16, 30, 16, 31), "G": (14, 16, 19, 17, 14),
    "H": (17, 17, 31, 17, 17), "I": (14, 4, 4, 4, 14),
    "K": (17, 18, 28, 18, 17), "L": (16, 16, 16, 16, 31),
    "N": (17, 25, 21, 19, 17), "O": (14, 17, 17, 17, 14),
    "P": (30, 17, 30, 16, 16), "R": (30, 17, 30, 18, 17),
    "S": (15, 16, 14, 1, 30), "T": (31, 4, 4, 4, 4),
    "V": (17, 17, 17, 10, 4), "X": (17, 10, 4, 10, 17),
    "Y": (17, 10, 4, 4, 4),
}


def packed(pixels):
    return bytes((first << 4) | second for first, second in zip(pixels[::2], pixels[1::2]))


def set_tile(buffer, index, pixel):
    base = index // 32 * 1024 + index % 32 * 4
    for y in range(8):
        start = base + y * 128
        buffer[start:start + 4] = packed([pixel(x, y) for x in range(8)])


def glyph(character):
    if character == " ":
        return 1
    if character in ":.":
        return 68 + ":.".index(character)
    if character.isdigit():
        return 32 + int(character)
    return 42 + ord(character) - ord("A")


road = bytearray(1024)
set_tile(road, 0, lambda x, y: 0)
set_tile(road, 1, lambda x, y: 1 + ((3 * x + 5 * y) % 11 == 0))
set_tile(road, 2, lambda x, y: 3)
set_tile(road, 3, lambda x, y: 4 if x < 2 else 3)
set_tile(road, 4, lambda x, y: 4 if x > 5 else 3)
set_tile(road, 5, lambda x, y: 5 if 3 <= x <= 4 else 3)
set_tile(road, 6, lambda x, y: 6 if y < 2 or x == 1 else 7)
set_tile(road, 7, lambda x, y: 9 if (x + 2 * y) % 7 == 0 else 8)
set_tile(road, 8, lambda x, y: 10 if y in (1, 6) else (11 if x == 0 else 12))

hud = bytearray(3072)
set_tile(hud, 1, lambda x, y: 1)
for character, lines in GLYPHS.items():
    set_tile(hud, glyph(character), lambda x, y: 2 if 1 <= x <= 5 and
             1 <= y <= 5 and lines[y - 1] & (1 << (5 - x)) else 1)

if "--hud-only" in sys.argv[2:]:
    (OUT / "hud.bin").write_bytes(hud)
    sys.exit(0)

map_a, map_b = bytearray(8192), bytearray(8192)


def write_cell(buffer, x, y, value):
    assert 0 <= x < 64 and 0 <= y < 64
    buffer[2 * (y * 64 + x)] = value


for y in range(64):
    left = 7 + round(3 * math.sin(y * math.tau / 64))
    for x in range(2, 30):
        lane = x - left
        if lane == 0:
            tile = 3
        elif lane == 16:
            tile = 4
        elif 0 < lane < 16:
            tile = 5 if lane in (5, 11) and y % 4 < 2 else 2
        elif 24 <= y < 38:
            tile = 7
        else:
            tile = 6 if (x + 2 * y) % 13 == 0 else 1
        if 27 <= y < 34 and 0 <= lane <= 16:
            tile = 8
        write_cell(map_a, x, y, tile)

for row, text in ((10, "P1 TEST"), (12, "SPACE COIN"), (14, "ENTER PLAY")):
    for column, character in enumerate(text, (32 - len(text)) // 2):
        write_cell(map_b, column, row, glyph(character))
for row in (25, 26, 27):
    for column in range(32):
        write_cell(map_b, column, row, 1)
hud_text = " C0 V0 H204 SPR12 LATE0 HITS0 "
hud_row = bytes(value for char in hud_text.ljust(32) for value in (glyph(char), 0))
map_b[25 * 128:25 * 128 + len(hud_row)] = hud_row

sprites = bytearray(2048)
for y in range(16):
    for pattern, body, glass in ((0, 13, 14), (1, 6, 7), (2, 15, 9)):
        pixels = []
        for x in range(16):
            if pattern == 2:
                color = body if abs(x - 7) + abs(y - 7) <= 7 else 0
            elif 4 <= x <= 11 and 1 <= y <= 14:
                color = glass if 5 <= y <= 7 else body
            elif x in (3, 12) and y in (3, 4, 11, 12):
                color = 2
            else:
                color = 0
            pixels.append(color)
        start = 128 * y + 8 * pattern
        sprites[start:start + 8] = packed(pixels)

for name, data in (("road", road), ("hud", hud), ("map-a", map_a),
                   ("map-b", bytes(value for row in (10, 12, 14, 25, 26, 27)
                                  for value in (row,) + tuple(map_b[row * 128:row * 128 + 64]))), ("sprites", sprites), ("hud-row", hud_row)):
    (OUT / f"{name}.bin").write_bytes(data)
