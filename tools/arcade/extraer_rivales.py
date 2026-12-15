"""Transcode the World-set traffic pointer tables into ASCII16 records."""
from pathlib import Path
import struct
import sys
from pista import Course, program_roms
sys.path.insert(0,str(Path(__file__).resolve().parents[2] / "v9990/arcade"))
from world_ground import material_rows

def extract(low, high, table, origin=0x8000):
    def data(address):
        return (high, address - 0x180000) if address >= 0x180000 else (low, address)

    def words(address, n):
        return struct.unpack_from(f">{n}H", *data(address))

    cars = []
    classes = {9: 0, 7: 1, 8: 2, 6: 3, 15: 4}
    while True:
        pointer = struct.unpack_from(">I", *data(table))[0]
        if pointer == 0xffffffff:
            break
        graphic, trigger, offset, x, speed, _ = words(pointer, 6)
        if trigger == 0xffff:
            break
        car = (max(0, trigger - 296), (trigger-offset)&65535, x, speed)
        pointer += 12
        script = bytearray()
        while words(pointer, 1)[0] != 0xffff:
            at, op = words(pointer, 2)
            if op not in (16, 30, 31, 33, 38):
                raise ValueError(f"Unimplemented traffic opcode {op} at {pointer:x}")
            script.extend(struct.pack("<HB", at, op))
            pointer += 4
        script.extend(b"\xff\xff")
        cars.append((car, classes[(graphic >> 1) & 15], bytes(script)))
        table += 4
    data = bytearray()
    scripts = bytearray()
    addresses = {}
    for car, body, script in cars:
        if script not in addresses:
            addresses[script] = origin + 11*len(cars) + 2 + len(scripts)
            scripts.extend(script)
        data.extend(struct.pack("<5HB", *car, addresses[script], body<<3))
    return data + b"\xff\xff" + scripts


def add_road(cars, alternative, course, ground, shapes, *, volcanic=False):
    # $15CF8 needs the unwrapped road direction even when an actor is 256px
    # from the viewport. $15E7C needs both front tyres. Pre-resolve their
    # friction class wherever all possible tyre positions agree.
    if max(len(cars), len(alternative)) > 0x800:
        raise ValueError("Invalid vehicle list")
    height, width = len(ground), len(ground[0])
    # A nonuniform tyre response requires a pixel query on the Z80. The
    # existing shortcut also needs both wheels in the same friction class.
    kinds = []
    for cell in shapes:
        effects = {ink if ink in (1,2) else 0 for ink in cell}
        kinds.append(effects.pop() if len(effects)==1 else 3)
    brake = [bytes(kinds[i] for i in row) for row in ground]
    friction = []
    for y, row in enumerate(brake):
        line = []
        for x,first in enumerate(row):
            uniform = all(brake[min(y+dy,height-1)][(x+dx)%width] == first
                          for dx in (-1,0,1) for dy in range(3))
            line.append(first if uniform else 3)
        friction.append(line)

    # Eight 8x8 rows by 32 columns of road rules fit in one Z80 page.
    # Bit 5/6 records whether a left/right neighbour changes direction.
    # The game's lateral probes are 6.25 pixels apart and can cross just
    # one tile edge, even when that edge is between metatiles or banks.
    ring = len(ground[0]) == 32
    width = 32 if ring else 96
    road = []
    for y, brakes in enumerate(friction):
        section = course.section((y & ~3) * 8)
        left = section[2] // 8
        right = left + 4*section[3]
        row = bytearray(width)
        for x in range(max(0,left),min(width,right)):
            direction = course.cell(x*8,y*8)[0] >> 13
            # $161CC stops traffic on lava even without a lateral impact.
            # Probe both tyres on lava tiles, including partial shoreline
            # masks. Marking every adjacent tile would overflow 256 pages.
            brake = 3 if volcanic and 10 in shapes[ground[y][x]] else brakes[x]
            row[x] = (direction if direction >= 2 else 0) | brake << 3
        padded = bytes([row[-1] if ring else 0]) + row + bytes([row[0] if ring else 0])
        road.append(bytes(v | (0x20 if (v ^ padded[x]) & 7 else 0)
                            | (0x40 if (v ^ padded[x+2]) & 7 else 0)
                          for x,v in enumerate(row)))

    # Match the arcade lookup above the gate: repeat the last 32px
    # metatile up to Y=$BFFF. At $C000 and above the Z80 reads a void tile.
    if height % 8 or height > 6144:
        raise ValueError("Invalid traffic course height")
    road.extend(road[-4:] * ((6144-height)//4))
    pages = {bytes(256): 0}
    directory = bytearray(3072)
    for x in range(0,width,32):
        for y in range(0,6144,8):
            pattern = b"".join(row[x:x+32] for row in road[y:y+8])
            page = pages.setdefault(pattern,len(pages))
            if page > 255:
                raise ValueError("Traffic road needs more than 256 different pages")
            directory[(x//32)*1024 + y//8] = page
    # The first command bank has room for both halves of each pointer.
    # Bit 5 of H selects its CPU-address byte after reading its mapper byte.
    first = cars.ljust(0x800,b"\0") + bytes(1 + page//64 for page in directory)
    first = first.ljust(0x2800,b"\0") + bytes(0x80 + page%64 for page in directory)
    first = first.ljust(0x3800,b"\0") + alternative
    return first.ljust(16384,b"\0") + b"".join(pages)


if __name__ == "__main__":
    if len(sys.argv) not in (3, 4):
        raise SystemExit("Uso: extraer_rivales.py SET.zip [VOLCADO_MAME] DIRECTORIO")
    # The previous command accepted a capture between source and destination.
    # The complete-width curve data now comes directly from the course ROM.
    source, directory = Path(sys.argv[1]), Path(sys.argv[-1])
    resources = Path(__file__).resolve().parents[2] / "v9990" / "recursos"
    low, high = program_roms(source)
    tables = struct.unpack_from(">5I", low, 0xb9a0)
    alternatives = struct.unpack_from(">5I", low, 0xb9b8)
    for stage, table in enumerate(tables, 1):
        source = directory if (directory / f"terreno{stage}.zlib").exists() else resources
        ground, shapes = material_rows(source,stage)
        course = Course(low, high, stage)
        alternate = extract(low, high, alternatives[stage-1], 0xb800)
        data = add_road(extract(low, high, table), alternate, course, ground, shapes,
                        volcanic=stage == 4)
        (directory / f"enemigos{stage}.bin").write_bytes(data)
