"""Build the four native grass overlays as fixed P1 patterns 240 through 255."""
import struct
import zlib
from world_ground import material_rows
from pathlib import Path

RESOURCES = Path(__file__).resolve().parents[1] / "recursos"


def grass_patterns(out):
    raw = zlib.decompress((RESOURCES / "hierba.zlib").read_bytes())
    if len(raw) != 4*512 + 32:
        raise ValueError("Expected four native 32x32 grass patterns and palette 12")
    background = list(struct.iter_unpack("BBB", (out / "palette2.bin").read_bytes()[:48]))
    inks = [0]
    for color, in struct.iter_unpack(">H", raw[-30:]):
        rgb = [(color >> shift) & 31 for shift in (0, 5, 10)]
        def error(index):
            return sum(w*(a-b)**2 for w,a,b in zip((2,4,1),rgb,background[index]))
        inks.append(min(range(1,16), key=error))

    sheet = bytearray(2048)
    for frame in range(4):
        for y in range(32):
            for x in range(32):
                native = x*32 + 31-y
                ink = raw[frame*512 + native//2] >> (0 if native & 1 else 4) & 15
                part = 4*frame + 2*(y//16) + x//16
                dest = 128*(y%16) + 8*part + (x%16)//2
                sheet[dest] |= inks[ink] << (0 if x & 1 else 4)

    # Rural grass can extend across a junction. Compute the extent with all
    # world columns and only shortcut complete pages in viewport X=0.
    rows, cells = material_rows(RESOURCES,2)
    has_grass = {i for i,cell in enumerate(cells) if 6 in cell}
    grassy = [y for y,row in enumerate(rows) if has_grass.intersection(row)]
    low, high = max(0,8*min(grassy)-255), 8*max(grassy)+7
    pages = [y//32 for y in range(0,len(rows)-31,32)
             if all(line[:32] == bytes([6])*32 for line in rows[y:y+32])]
    first = next(iter(pages),255)
    past = first
    while past in pages:
        past += 1
    (out / "grass_bounds.inc").write_text(
        f"GrassFirstPage equ {low//256}\nGrassPastPage equ {high//256+1}\n"
        f"GrassFullFirstPage equ {first}\nGrassFullPastPage equ {past}\n")
    return sheet
