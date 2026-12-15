"""Pack stage-four emitters, launch tables and native rock art from the World set."""
import argparse
import struct
import zlib
from functools import lru_cache
from pathlib import Path


# $166EE: five foreground inks, six background inks and twelve vent inks.
# Keep the original indices. The same RGB555 value may mean different
# animation tracks, even within rows of the same captured road.
def extract_lava(capture, program, output):
    from world_art import world_tiles, load_world
    from arcade_art import arcade_cell

    tagged = {(0,)*64: bytes(64)}

    @lru_cache(maxsize=None)
    def identify(record):
        key = arcade_cell(record)
        marked = bytearray(record)
        for offset in (0, 68):
            bank = record[offset+3] & 127
            inks = [0]*16
            if bank == 17:
                inks[1:6] = range(5, 10)
            elif bank == 33:
                inks[10:] = range(10, 16)
            struct.pack_into(">16H", marked, offset+36, *inks)
        mask = bytes(arcade_cell(bytes(marked)))
        if tagged.setdefault(key, mask) != mask:
            raise ValueError("Ambiguous lava pattern in the captured world")
        return key

    tiles, rows = world_tiles(4, capture, compose=identify)
    original, world = load_world(4)
    if tiles != original or list(map(tuple, rows)) != world:
        raise ValueError("Lava masks require the matching stage-four capture")
    rom = program.read_bytes()
    cycle = bytearray()
    for step in range(8):
        for table, count in ((0x1688a, 5), (0x16a1e, 6), (0x1690e, 12)):
            ptr, = struct.unpack_from(">I", rom, table+step*4)
            colors = rom[ptr+1:ptr+4*count:2]
            # MOVEM copies D0..D7/A2..A4, then MOVE.L places the final
            # longword BEFORE them, in bank 12 ink 2.
            if table == 0x1690e:
                colors = colors[-2:] + colors[:-2]
            cycle.extend(colors)
    output.write_bytes(zlib.compress(cycle+b"".join(tagged[t] for t in tiles),9))


# Five stable P1 entries for black, road, lane markings and the two
# browns. The other eleven can hold water and cliff shades before $6100.
STABLE = (0, 0x4631, 0x675b, 0x0085, 0x214b)
APPROACH = STABLE + (0x2000, 0x2c00, 0x3800, 0x4400, 0x0421, 0x10e8,
                     0x2dae, 0x3a11, 0x4674, 0x3def, 0x2148)


def lava_data(resources):
    raw = zlib.decompress((resources / "lava.zlib").read_bytes())
    cycle = list(struct.iter_unpack(">23H", raw[:8*46]))
    return cycle, raw[8*46:]


def lava_road(output, resources, tiles, world, distance):
    cycle, masks = lava_data(resources)
    if len(masks) != len(tiles)*64:
        raise ValueError("Lava mask count differs from the stage-four world")
    (output / "lava.bin").write_bytes(bytes((color >> shift) & 31
        for frame in cycle for color in frame[:11] for shift in (0,5,10)))

    # Both banks of the scrolling ring can hold the same graphic at
    # different distances. Give its early and late uses separate patterns.
    # The last water tile ends at $6007. Leave the entire visible window
    # on stable inks when the palette changes at distance $6100.
    colors = {color for tile in tiles for color in tile}
    def indices(palette):
        return {c: min(range(len(palette)), key=lambda i: distance(c, palette[i])) for c in colors}
    early, late = indices(APPROACH), indices(STABLE)
    patterns = {bytes(64): 0}
    maps = [[], []]
    for i, tile in enumerate(tiles):
        marks = masks[i*64:i*64+64]
        before = bytes(early[c] for c in tile)
        after = bytes(tag or late[c] for tag,c in zip(marks,tile))
        maps[0].append(before)
        maps[1].append(after)
    rows = []
    for y, row in enumerate(world):
        source = maps[y*8 >= 0x6100]
        rows.append([patterns.setdefault(source[i],len(patterns)) for i in row])
    return list(APPROACH), patterns, rows


def extract(capture, program, output):
    snapshot = (capture / "stage4-26627-20632.bin").read_bytes()
    rom = program.read_bytes()
    vents = bytearray()
    for offset in range(0x1221A, len(rom), 8):
        y, x, kind, wide, direction, _ = struct.unpack_from(">HH4B", rom, offset)
        if y == 0xFFFF:
            break
        if kind == 9:
            vents.extend(struct.pack("<HHBB", y, x, wide, direction))
    if len(vents) != 55 * 6:
        raise ValueError("Incomplete volcano emitters at $1221A")

    tables = rom[0xD928:0xD9A8] + rom[0xDE72:0xDE92] + rom[0xDEC8:0xDED4]
    # The capture stores 64 KiB of character RAM, 4 KiB of SAT and the
    # palette bus. Each palette byte is on the low lane of a 16-bit word.
    palette_start = 65536 + 4096
    palettes = snapshot[palette_start + 12 * 64 + 1:palette_start + 14 * 64:2]
    shapes = snapshot[94 * 512:106 * 512]
    output.write_bytes(zlib.compress(shapes + palettes + tables + vents, 9))


def select_inks(native_colors, patterns, palettes):
    histogram = [0] * 16
    for packed in patterns:
        histogram[packed >> 4] += 1
        histogram[packed & 15] += 1
    candidates = []
    for bank, palette in enumerate(palettes):
        inks = [0]
        total = 0
        for index, (word,) in enumerate(struct.iter_unpack(">H", native_colors[2:]), 1):
            rgb = tuple((word >> shift) & 31 for shift in (0, 5, 10))
            errors = [sum(weight * (a - b) ** 2 for weight, a, b in zip((2, 4, 1), color, rgb))
                      for color in palette]
            ink = min(range(1, len(palette)), key=errors.__getitem__)
            inks.append(ink)
            total += errors[ink] * histogram[index]
        candidates.append((total, bank, inks))
    _, bank, inks = min(candidates)
    return bank * 64, inks


def pose_distance(left, right):
    # Changed silhouette pixels carry more weight than a mismatch inside it.
    return sum(6 if (a == 0) != (b == 0) else a != b for a, b in zip(left, right))


def pack_volcano(out, place, resources, blue_turns, rivals):
    raw = zlib.decompress((resources / "volcan.zlib").read_bytes())
    if len(raw) != 6710:
        raise ValueError("Invalid stage-four volcano data")
    art, colors, vectors, rates, rolling, directions, events = struct.unpack(
        "6144s64s128s16s16s12s330s", raw)
    banks = (out / "palette4.bin").read_bytes()[:96] + (out / "rival_colors.bin").read_bytes()
    palettes = [list(struct.iter_unpack("3B", banks[i:i + 48])) for i in range(0, 192, 48)]
    # Bank 12 on the arcade pulses with the lava. Match each vent ink
    # across all eight steps instead of matching a single captured frame.
    cycle, _ = lava_data(resources)
    vent_attr = 0
    vent_inks = [0]
    for ink in range(1,16):
        def error(index):
            total = 0
            for frame in cycle:
                source = frame[11+ink-2] if 2 <= ink <= 13 else struct.unpack_from(">H", colors, ink*2)[0]
                target = (STABLE+frame[:11])[index]
                total += sum(w*(((source>>s)&31)-((target>>s)&31))**2 for w,s in ((2,0),(4,5),(1,10)))
            return total
        vent_inks.append(min(range(1,16), key=error))
    # Falling rocks never use an animated palette entry.
    palettes[0] = palettes[0][:len(STABLE)]
    rock_attr, rock_inks = select_inks(colors[32:], art[1024:], palettes)

    poses = []
    for index, code in enumerate((94, 95, 95, *range(96, 106))):
        inks = vent_inks if index < 3 else rock_inks
        pixels = bytearray()
        for y in range(32):
            for x in range(32):
                # Rotate the native monitor upright and flip the right vent.
                source = (31 - x if index == 2 else x) * 32 + 31 - y
                packed = art[(code - 94) * 512 + source // 2]
                pixels.append(inks[packed & 15 if source & 1 else packed >> 4])
        poses.append(bytes(pixels))
    for pose in poses[7:13]:
        poses.append(b"".join(pose[y:y + 32][::-1] for y in range(0, 1024, 32)))

    common = bytearray(0x7800)
    for offset, data in ((0, (out / "sprites.bin").read_bytes()), (0x4000, blue_turns),
                         (0x5000, (out / "explosion.bin").read_bytes()), (0x5800, rivals)):
        common[offset:offset + len(data)] = data
    common[0x1800:0x3000] = (out / "road4-actor-patterns.bin").read_bytes()

    # The low 240 P1 patterns are common. Each sheet reserves four full poses
    # for this scene, selected from the visible single and double vents.
    layouts = ((3, 4, 5, 6), (0, 3, 4, 6), (1, 2, 3, 6), (0, 1, 2, 3))
    pages = bytearray()
    mapping = []
    for sheet, layout in enumerate(layouts):
        grid = bytearray(2048)
        for slot, pose in enumerate(layout):
            pixels = poses[pose]
            for y in range(32):
                for x in range(0, 32, 2):
                    tile = 4 * slot + 2 * (y // 16) + x // 16
                    offset = (y % 16) * 128 + 8 * tile + x % 16 // 2
                    grid[offset] = pixels[y * 32 + x] * 16 + pixels[y * 32 + x + 1]
        if sheet < 3:
            pages.extend(common + grid)
        else:
            place("VolcLast", grid)
        for index, pose in enumerate(poses):
            candidates = [i for i in layout if (i < 3) == (index < 3)] or layout
            match = min(candidates, key=lambda i: pose_distance(pose, poses[i]))
            mapping.append(240 + 4 * layout.index(match))
        mapping.extend([0] * (32 - len(poses)))
    place("VolcSheets", pages)

    def line(values, unit="db"):
        return "        " + unit + " " + ",".join(map(str, values))

    asm = [f"VolcVentAttr equ {vent_attr}", f"VolcRockAttr equ {rock_attr}", "VolcEvents:"]
    for y, x, width, direction in struct.iter_unpack("<HHBB", events):
        asm.extend((line((y, x), "dw"), line((width, direction))))
    asm.extend((line([65535], "dw"), "VolcLaunchCycle:", line(struct.unpack(">8H", rates)),
                "VolcLanding:", line(rolling), "VolcDirections:", line(directions), "VolcVectors:"))
    for x, y in struct.iter_unpack(">hh", vectors):
        asm.append(line((y, x), "dw"))
    asm.extend(("VolcPatterns:", line(mapping), "VolcMasks:"))
    for pixels in poses[3:13]:
        for y in range(32):
            row = pixels[32 * y:32 * y + 32]
            asm.append(line(sum((row[x + k] != 0) << k for k in range(8)) for x in range(0, 32, 8)))
    (out / "volcan_tables.inc").write_text("\n".join(asm) + "\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--lava", action="store_true")
    for argument in ("capture", "program", "output"):
        parser.add_argument(argument, type=Path)
    options = parser.parse_args()
    action = extract_lava if options.lava else extract
    action(options.capture, options.program, options.output)
