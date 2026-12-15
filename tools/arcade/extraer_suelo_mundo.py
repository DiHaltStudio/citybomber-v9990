"""Build the terrain and flank geometry used by $DFAA in all available world columns."""
import argparse
from functools import lru_cache
from pathlib import Path
import struct
import zlib

from pista import Course, program_roms, urban_buildings

WORDS = struct.Struct(">4H")


def terrain(program, front, back, fa, ba):
    """Return all 64 D4 materials and eight solid-front flank masks in native orientation."""
    f = 0xe36c + ((front >> 4) & 0x1f8)
    b = 0xe36c + ((back >> 4) & 0x1f8)
    full = bytes(program[f+y] & program[f+y+512] if front & 0x78 else 0 for y in range(8))
    top = ((front * 2) & 15) + ((fa >> 3) & 1)
    middle = ((back * 2) & 15) + ((ba >> 3) & 1)
    bottom = (back >> 3) & 15
    pixels = bytes(top if program[f+y] & (1<<x) else middle if program[b+y] & (1<<x)
                   else bottom for y in range(8) for x in range(8))
    return pixels, full


def address_list(rows, start):
    """Share equal rows. Each entry is an absolute pointer in the mapper's $8000 window."""
    data = bytearray()
    addresses = {}
    table = bytearray()
    for row in rows:
        if row not in addresses:
            addresses[row] = start + 2*len(rows) + len(data)
            data.extend(row)
        table.extend(struct.pack("<H", addresses[row]))
    return table + data


def build(low, high, capture, stage):
    course = Course(low, high, stage)
    buildings = urban_buildings(low, high) if stage == 1 else {}
    origins = (capture / f"origen{stage}.raw").read_bytes()
    words = (capture / f"masks{stage}.raw").read_bytes()
    height = len(origins)
    gate, = struct.unpack_from(">H", low, 0x3a60+2*(stage-1))
    if height != gate//8+32 or len(words) != 32*height*WORDS.size:
        raise ValueError(f"Incomplete capture for stage {stage}")
    width = 32 if stage == 3 else 96
    decode = lru_cache(None)(lambda f,b,fa,ba: terrain(low, f,b,fa,ba))
    cells = {bytes([i])*64:i for i in range(16)}
    shapes = {bytes(8):0}
    tiles = []
    face_rows = []
    for y, origin in enumerate(origins):
        section = course.section(y*8)
        left = section[2] // 8
        right = left + 4*section[3]
        row = bytearray()
        flanks = bytearray()
        for x in range(width):
            if stage == 3 or left <= x < right and origin <= x < origin+32:
                cell = WORDS.unpack_from(words, (y*32+x%32)*8)
            elif left <= x < right:
                f, _, fa = course.cell(x*8,y*8)
                b, _, ba = course.cell(x*8,y*8,False)
                if (y,x) in buildings:
                    f, graphic = buildings[y,x]
                    if graphic:
                        fa = 16 + (graphic >> 12) + ((graphic & 0x0400) >> 3)
                cell = (f,b,fa,ba)
            else:
                cell = (0,0,0,0)
            pixels, face = decode(*cell)
            row.append(cells.setdefault(pixels,len(cells)))
            if any(face):
                flanks.extend((x, shapes.setdefault(face,len(shapes))))
        tiles.append(row)
        face_rows.append(bytes(flanks)+b"\xff")
    blocks = {}
    columns = []
    for y in range(0,height,4):
        line = bytearray()
        for x in range(0,width,4):
            block = b"".join(row[x:x+4] for row in tiles[y:y+4])
            line.append(blocks.setdefault(block,len(blocks)))
        columns.append(bytes(line))
    directory = address_list(columns,0x8000)
    if len(directory)>0x3000 or len(blocks)>256 or len(shapes)>32:
        raise ValueError(f"Stage {stage} exceeds the Z80 terrain addressing limits")
    ground = directory.ljust(0x3000,b"\0") + b"".join(blocks)
    pixels = b"".join(cells)
    faces = b"".join(shapes).ljust(256,b"\0") + address_list(face_rows,0x8100)
    if max(map(len,(ground,pixels,faces)))>16384:
        raise ValueError("Geometry bank overflow")
    return struct.pack("<HH",len(ground),len(pixels)) + ground + pixels + faces


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("rom", type=Path)
    p.add_argument("capture", type=Path)
    p.add_argument("output", type=Path)
    p.add_argument("stages", type=int, nargs="+", choices=range(1,6))
    args = p.parse_args()
    low, high = program_roms(args.rom)
    for stage in args.stages:
        raw = build(low,high,args.capture,stage)
        (args.output / f"terreno{stage}.zlib").write_bytes(zlib.compress(raw,9))
        print(f"Stage {stage}: {len(raw)} bytes of terrain and flank geometry")
