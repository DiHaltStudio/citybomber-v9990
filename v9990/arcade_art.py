"""Convert the recorded arcade graphics into V9990 P1 patterns and names."""
import csv
import json
import math
import struct
import subprocess
import sys
import zlib
from collections import Counter
from functools import lru_cache
from pathlib import Path

HERE = Path(__file__).resolve().parent
REFERENCE = HERE.parent / "original" / "referencia"
RGB = tuple(tuple((channel << 3) | (channel >> 2) for channel in
                  ((i & 31), (i >> 5) & 31, (i >> 10) & 31)) for i in range(32768))


def rgb555(r, g, b):
    return (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10)


@lru_cache(maxsize=None)
def arcade_cell(record):
    """Composite the arcade planes, then turn the physical tile 90° CCW."""
    planes = []
    for offset in (0, 68):
        tile, attr = struct.unpack_from(">HH", record, offset)
        if not (tile & 0xf800):
            continue
        pattern = record[offset + 4:offset + 36]
        colors = struct.unpack_from(">16H", record, offset + 36)
        opaque = not (tile & 0x2000) or (tile & 0xc000) == 0x4000
        category = int(bool(tile & 0x1000 or tile & 0x4000))
        planes.append((category, offset, pattern, colors, opaque, attr & 0x80, tile & 0x0800))
    result = [0] * 64
    for _, _, pattern, colors, opaque, flip_x, flip_y in sorted(planes):
        for y in range(8):
            for x in range(8):
                native_x = y if flip_x else 7 - y
                native_y = 7 - x if flip_y else x
                packed = pattern[4 * native_y + native_x // 2]
                ink = packed & 15 if native_x & 1 else packed >> 4
                if ink or opaque:
                    result[y * 8 + x] = colors[ink] & 32767
    return tuple(result)


def route_source(source):
    data = zlib.decompress((HERE / "recursos" / source).read_bytes())
    header = 5  # Frame, row number and native horizontal scroll.
    rows, histogram = [], Counter()
    frequencies = Counter()
    stride = header + 32 * 136
    for start in range(0, len(data), stride):
        frame, row_id = struct.unpack_from(">HH", data, start)
        if row_id != len(rows):
            raise ValueError(f"Missing road row {row_id} at MAME frame {frame}")
        row = [arcade_cell(data[offset:offset + 136])
               for offset in range(start + header, start + stride, 136)]
        frequencies.update(row)
        rows.append(row)
    for tile, count in frequencies.items():
        for color, pixels in Counter(tile).items():
            histogram[color] += count * pixels
    return rows, histogram


def distance(first, second):
    return sum(weight * (a - b)**2 for weight, a, b in zip((2, 4, 1), RGB[first], RGB[second]))


def quantize(counts, fixed=(0,)):
    """Choose 15 representative RGB555 colors plus backdrop black."""
    weights = {c: math.sqrt(n) for c, n in counts.items() if n and c}
    centers = list(fixed)
    nearest = {color: min(distance(center, color) for center in fixed) for color in weights}
    while len(centers) < 16 and any(nearest.values()):
        chosen = max(weights, key=lambda c: weights[c] * nearest[c])
        centers.append(chosen)
        nearest = {c: min(d, distance(c, chosen)) for c, d in nearest.items()}
    for _ in range(8):
        groups = [[] for _ in centers]
        for c in weights:
            groups[min(range(len(centers)), key=lambda i: distance(c, centers[i]))].append(c)
        for i, group in enumerate(groups[len(fixed):], len(fixed)):
            if not group:
                continue
            weight = sum(weights[c] for c in group)
            mean = [sum(RGB[c][ch] * weights[c] for c in group) / weight for ch in range(3)]
            centers[i] = min(group, key=lambda c: sum((RGB[c][ch]-mean[ch])**2 for ch in range(3)))
    return (centers + [0]*16)[:16]


def name_bytes(values):
    return struct.pack(f"<{len(values)}H", *values)


def pattern_sheet(tiles):
    output = bytearray(((len(tiles) + 31) // 32) * 1024)
    for n, tile in enumerate(tiles):
        for y in range(8):
            start = n // 32 * 1024 + n % 32 * 4 + y * 128
            row = tile[y * 8:y * 8 + 8]
            output[start:start + 4] = bytes(a * 16 + b for a, b in zip(row[::2], row[1::2]))
    return output


def road_assets(output, source, suffix, use_hedge_scenery=True):
    from arcade.world_art import load_world

    tiles, world = load_world(int(suffix or "1"))
    if suffix == "4":
        from arcade.volcano import lava_road
        palette, patterns, world = lava_road(output, HERE / "recursos", tiles, world, distance)
        return write_road(output, source, suffix, patterns, world, {}, palette)

    rows, counts = route_source(source)
    # The cattle share the road's palette on the ranch. Keep their outline
    # and hide distinct from the brown dirt that runs through the herd.
    fixed = (0, 6 | 4 << 5 | 1 << 10, 16 | 10 << 5 | 6 << 10) if suffix == "5" else (0,)
    palette = quantize(counts, fixed)
    if len(world) != len(rows):
        raise ValueError(f"World map and recorded road have different lengths for {source}")
    replaced_cells = {}
    scenery = []
    if suffix in ("2", "5"):
        if use_hedge_scenery:
            from arcade.roadside import hedge_scenery
            resources = HERE / "recursos"
            tree_art = zlib.decompress((resources / "arboles.zlib").read_bytes())
            clean_world = world.copy()
            scenery = hedge_scenery(tree_art, resources, tiles, world, int(suffix))
            print(f"Stage {suffix}: {len(scenery)} background hedges")
        (output / f"hedge{suffix}-positions.bin").write_bytes(
            b"".join(struct.pack("<HH", y, x) for y, x in scenery))
    colors = {color for tile in tiles for color in tile}
    inks = {c: min(range(16), key=lambda i: distance(c, palette[i])) for c in colors}
    patterns = {bytes(64): 0}
    tile_ids = []
    for tile in tiles:
        indexed = bytes(inks[c] for c in tile)
        tile_ids.append(patterns.setdefault(indexed, len(patterns)))
    if scenery:
        restore = bytearray()
        for y, x in scenery:
            left = (x-16)//8
            for row in range((y-16)//8, (y+16)//8):
                restore.extend(name_bytes([tile_ids[t] for t in clean_world[row][left:left+4]]))
                replaced_cells.setdefault(row, set()).update(range(left, left+4))
        (output / f"hedge{suffix}-restore.bin").write_bytes(restore)
    indexed_rows = [[tile_ids[t] for t in row] for row in world]
    return write_road(output, source, suffix, patterns, indexed_rows, replaced_cells, palette)


def write_road(output, source, suffix, patterns, world, replaced_cells, palette):
    from arcade.road import road_tables
    sheet = pattern_sheet(patterns)
    # First occupied VRAM address above plane A's road patterns for this stage.
    limit = {"": 0x18000, "2": 0x30000, "3": 0x18000, "4": 0x18000, "5": 0x10000}[suffix]
    if len(sheet) > limit:
        raise ValueError(f"{source}: road patterns exceed the VRAM limit at ${limit:05x}")
    (output / f"road{suffix}.bin").write_bytes(sheet)
    road_tables(output, suffix, world, replaced_cells)
    print(f"Road: {len(patterns)} patterns, {len(world[0])*8} pixels wide, {len(world)} rows")
    return palette


def pixels(path):
    raw = subprocess.check_output(["ffmpeg", "-v", "error", "-i", str(path),
                                   "-frames:v", "1", "-pix_fmt", "rgba", "-f", "rawvideo", "-"])
    return [rgb555(r, g, b) if a else -1 for r, g, b, a in struct.iter_unpack("BBBB", raw)]


def title_assets(output):
    source = pixels(REFERENCE / "creditos" / "pantalla.png")
    # Leave space for the live high score and start prompt below the imprint.
    screen = [0] * (256 * 212)
    for top, bottom, destination in ((10, 138, 0), (182, 230, 128)):
        for native_y in range(top, bottom):
            y = destination + native_y - top
            screen[256*y+16:256*y+240] = source[224*native_y:224*(native_y+1)]
    palette = quantize(Counter(screen))
    inks = {c: min(range(16), key=lambda i: distance(c, palette[i])) for c in set(screen)}
    ids = {bytes(64): 0}
    names = [0]*4096
    for ty in range(26):
        for tx in range(32):
            cell = bytes(inks[screen[(ty*8+y)*256+tx*8+x]] for y in range(8) for x in range(8))
            names[ty*64+tx] = ids.setdefault(cell, len(ids))
    (output / "title-map.bin").write_bytes(name_bytes(names))
    (output / "title.bin").write_bytes(pattern_sheet(ids))
    # Give the existing letter shades a travelling highlight. Inks shared
    # with the lower text keep their base values throughout the cycle.
    offsets = {2: 4, 5: 1, 6: 0, 8: 2, 10: 9, 12: 7}
    hue_ramp = ((12, 22, 31), (5, 28, 26), (23, 18, 31), (31, 14, 8))
    animated = bytearray()
    for frame in range(16):
        for ink in range(1, 13):
            base = tuple(ch >> 3 for ch in RGB[palette[ink]])
            if ink in offsets:
                phase = (frame - offsets[ink]) % 16
                hue = hue_ramp[phase // 4]
                weight = 8 - abs(phase - 8)
                base = tuple((a * (10 - weight) + b * weight) // 10
                             for a, b in zip(base, hue))
            elif ink in (1, 11):
                intensity = (10, 8, 6, 8)[frame % 4]
                base = tuple(ch * intensity // 10 for ch in base)
            animated.extend(base)
    (output / "title-colors.bin").write_bytes(animated)
    return palette


def put_sprite(sheet, index, block):
    start = index//16*2048 + index%16*8
    for y in range(16):
        row = block[y*16:y*16+16]
        offset = start + y*128
        sheet[offset:offset+8] = bytes(a*16+b for a,b in zip(row[::2], row[1::2]))


def sprite_strips(image):
    """Cover an indexed silhouette in 16px strips, keeping each strip centred."""
    parts = []
    for top in range(min(y for x, y in image), max(y for x, y in image)+1, 16):
        columns = sorted({x for x, y in image if top <= y < top+16})
        while columns:
            left = columns[0]
            block = bytes(image.get((left+x, top+y), 0)
                          for y in range(16) for x in range(16))
            parts.append((top, block, left))
            columns = [x for x in columns if x >= left+16]
    return parts


def return_poses(palette):
    """Slot 139, frames 4279..4377. At 4378 the driver regains control."""
    raw = zlib.decompress((HERE / "recursos/reentrada.zlib").read_bytes())
    if len(raw) != 8*512 + 64 + 3*512 + 32:
        raise ValueError("Incomplete airborne chassis or missing return palettes")
    colors = struct.unpack_from(">32H", raw, 8*512)
    inks = [min(range(1,16), key=lambda i: distance(c & 32767, palette[i])) for c in colors]
    # $8D7E rotates by -2 of 32 units on even divisors. The descriptor written
    # to the SAT lags the motion logic by one tick, as it does when steering.
    codes = (0,5,6,7,4,3,2,1,0,5,6,7,4,3,2,1)
    for divisor in range(30, 129):
        phase = (max(0, divisor-31)//2) % 16
        reverse = 4 <= phase < 12
        width = round(32 * (65536*128//divisor + 0x2ab) / 65536)
        size = min((32,40,48,64,80,96), key=lambda n: abs(n-width))
        # MAME rotates the monitor CCW. Its fixed SAT corner makes the centre
        # drift up and right as the pattern grows. Preserve that trajectory
        # even where sixteen P1 patterns limit the displayed scale.
        left = (width-size)//2 - 16
        top = 16 - (width+size)//2
        bank = 0 if divisor & 1 else 16
        image = {}
        for y in range(size):
            sx = (size-1-y)*32//size
            for x in range(size):
                sy = x*32//size
                pixel = sy*32+sx
                if reverse:
                    pixel = 1023-pixel
                pair = raw[codes[phase]*512 + pixel//2]
                ink = (pair >> (0 if pixel&1 else 4)) & 15
                if ink:
                    image[left+x, top+y] = inks[bank+ink]
        yield f"Return{divisor}", sprite_strips(image)

    splash_inks = [min(range(1,16), key=lambda i: distance(c & 32767, palette[i]))
                   for c in struct.unpack(">16H", raw[-32:])]
    for n in range(3):
        splash = raw[8*512+64+n*512:8*512+64+(n+1)*512]
        image = {}
        for y in range(32):
            for x in range(32):
                pixel = x*32+31-y
                ink = (splash[pixel//2] >> (0 if pixel&1 else 4)) & 15
                if ink:
                    image[x-16,y-16] = splash_inks[ink]
        yield f"Splash{n}", sprite_strips(image)


def skid_pages(palette):
    """Four SAT quadrants per heading, in the order of the 68000 table at $9992."""
    raw = zlib.decompress((HERE / "recursos/patinazo.zlib").read_bytes())
    if len(raw) != 4*8*512 + 32:
        raise ValueError("Incomplete native skid patterns")
    colors = struct.unpack(">16H", raw[-32:])
    inks = [0] + [min(range(1,16), key=lambda i: distance(color & 32767, palette[i]))
                  for color in colors[1:]]
    # Each nibble is a 32x32 character index or index | 8 for both flips.
    descriptors = (0,1,2,3,4,15,14,13,8,9,10,11,12,7,6,5)
    sheets = bytearray(16*2048)
    for chassis in range(4):
        for heading, descriptor in enumerate(descriptors):
            start = (8*chassis + (descriptor & 7)) * 512
            for q in range(4):
                tile = bytearray()
                for y in range((q//2)*16, (q//2+1)*16):
                    for x in range((q%2)*16, (q%2+1)*16):
                        pixel = x*32 + 31-y  # ROT270
                        if descriptor & 8:
                            pixel = 1023-pixel
                        pair = raw[start + pixel//2]
                        tile.append(inks[(pair >> (0 if pixel & 1 else 4)) & 15])
                put_sprite(sheets, 64*chassis + 4*heading + q, tile)
    return sheets


def jump_patterns(output, sheet, palette):
    """Generate pre-scaled SAT compositions from the captured arcade poses."""
    data = json.loads(zlib.decompress((HERE / "recursos/saltos.zlib").read_bytes()))
    def color_indices(pose):
        result = []
        for color, in struct.iter_unpack(">H", bytes.fromhex(pose["rgb555"])):
            ink = 0 if color == 65535 else min(range(1,16), key=lambda i: distance(color, palette[i]))
            result.append(ink)
        return result

    ids = {}
    groups = {"Normal": [(0, "Ground")], "High": []}
    frames = {"Ground": [(-16, 0, -8), (0, 1, -8)]}
    captured = dict(data["ground"])
    for pose in data["poses"]:
        name = "Frame" + str(pose["frame"])
        groups["Normal" if pose["frame"] < 3900 else "High"].append((pose["height"], name))
        captured[name] = pose
    for name, pose in captured.items():
        w,h=pose["w"],pose["h"]
        inks=color_indices(pose)
        entries=[]
        for y0 in range(0,h,16):
            # Align each SAT row to its own silhouette. A narrow tail beneath
            # a pair of broad wings often fits a single 16-pixel pattern.
            occupied = [x for x in range(w) if any(
                inks[y*w+x] for y in range(y0, min(y0+16, h)))]
            if not occupied:
                continue
            for x0 in range(occupied[0], occupied[-1]+1, 16):
                tile = bytes(inks[(y+y0)*w + x+x0] if y+y0 < h and x+x0 < w else 0
                             for y in range(16) for x in range(16))
                if any(tile):
                    index = ids.setdefault(tile, len(ids)+7)
                    if index >= 96:
                        raise ValueError("Player poses exceed the reserved 7..95 pattern range")
                    put_sprite(sheet, index, tile)
                    entries.append((pose["y"]+y0, index, pose["x"]+x0))
        frames[name] = entries

    # Slots 32..47 are the chassis window on every sprite sheet. Keep the
    # seven large wing poses at their original cache addresses. The smaller
    # poses and the steering atlas live above the ranch rotor's cache.
    page_tiles = []
    poses = {}
    poses["Ground"] = (0, frames["Ground"])
    high_cache = bytearray(7*2048)
    tiles_by_id = {i: tile for tile, i in ids.items()}

    def cache_pose(name, parts):
        unique = {tile for dy, tile, dx in parts}
        if len(unique) > 16:
            raise ValueError(f"{name} cannot fit the chassis window")
        if not page_tiles or len(unique | page_tiles[-1].keys()) > 16:
            page_tiles.append({})
        page = page_tiles[-1]
        entries = [(dy, 32 + page.setdefault(tile, len(page)), dx) for dy, tile, dx in parts]
        poses[name] = (17 + len(page_tiles) - 1, entries)

    def indexed_pose(entries):
        return [(dy, tiles_by_id[index], dx) for dy, index, dx in entries]

    for name, entries in frames.items():
        if name == "Ground":
            continue
        first = entries[0][1]
        paged = (32, 38, 43, 48, 55, 63, 76)
        if first in paged:
            page = paged.index(first)
            for _, index, _ in entries:
                put_sprite(high_cache, 16*page + index-first, tiles_by_id[index])
            poses[name] = (1 + page,
                           [(y, 32 + i - first, x) for y, i, x in entries])
        else:
            cache_pose(name, indexed_pose(entries))

    # Rotate the port's own indexed chassis about the same centre as the
    # SAT. Sample pixel centres so the 90-degree poses stay on the grid.
    for index in (0, 1):
        block = bytearray()
        for y in range(16):
            start = y * 128 + index * 8
            for pair in sheet[start:start + 8]:
                block.extend((pair >> 4, pair & 15))
        tiles_by_id[index] = bytes(block)
    # Best-fit rotations of the upright silhouette, measured in character
    # RAM at frames 3599, 3720, 3415 and 3954 respectively. The artwork
    # leans less than the direction of travel. Arrays run from left to right.
    tilt_degrees = {
        "Ground":      (-90, -40, -25, -9, 0, 10, 30, 50, 90),
        "Wings":       (-90, -46, -27, -9, 0,  9, 28, 46, 90),
        "Raised":      (-90, -44, -22,-11, 0, 11, 21, 46, 90),
        "RaisedWings": (-90, -44, -36,-12, 0, 13, 36, 46, 90),
    }
    headings = (1, -2, 2, 3, 4, -4, -3, -1)
    # Seed one sheet with both cruising turns (+22.5 and -45 degrees).
    page_tiles.append({})
    cruising_page = 16 + len(page_tiles)
    for base in tilt_degrees:
        pixels = {(dx+x, dy+y): tile[y*16+x] for dy,tile,dx in indexed_pose(frames[base])
                  for y in range(16) for x in range(16) if tile[y*16+x]}
        for heading in headings:
            angle = math.radians(tilt_degrees[base][heading+4])
            pivot_y = 0 if base == "Ground" else -2
            cs, sn = math.cos(angle), math.sin(angle)
            image = {}
            for y in range(-40, 40):
                for x in range(-40, 40):
                    sx = math.floor((x+.5)*cs + (y+.5-pivot_y)*sn)
                    sy = pivot_y + math.floor((y+.5-pivot_y)*cs - (x+.5)*sn)
                    ink = pixels.get((sx, sy))
                    if ink:
                        image[x, y] = ink
            cache_pose(f"{base}Turn{heading%16}", sprite_strips(image))

    for name, parts in return_poses(palette):
        cache_pose(name, parts)

    cache = bytearray(len(page_tiles)*2048)
    for n, page in enumerate(page_tiles):
        for tile, i in page.items():
            put_sprite(cache, n*16+i, tile)
    start = (cruising_page-17)*2048
    sheet[4096:6144] = cache[start:start+2048]
    spin_page = 17 + len(page_tiles)
    cache.extend(skid_pages(palette))
    if 0x58000 + len(cache) > 0x7c000:
        raise ValueError("Chassis cache overlaps the cinematic name tables")
    (output / "jump-cache.bin").write_bytes(high_cache)
    (output / "chassis-pages.bin").write_bytes(cache)
    lines = [f"SteerPageCount equ {len(cache)//2048}", f"CruisingPage equ {cruising_page}",
             f"SpinFirstPage equ {spin_page}"]
    lines.append("ReturnIndex:")
    lines.extend(f"        dw JumpPoseReturn{divisor}" for divisor in range(30,129))
    for i in range(4):
        # The fire table reuses the four always-resident crash quadrants.
        poses[f"Burn{i}"] = (0, [(y-16, 160+i*4+q, x-16)
                                for q,(x,y) in enumerate(((0,0),(16,0),(0,16),(16,16)))])
    for base in tilt_degrees:
        lines.append("Steer"+base+":")
        # Ground heading is in multiples of four, just like ShotVectors.
        for n in range(16):
            heading = min(n,4) if n < 8 else max(n-16,-4)
            lines.append("        dw JumpPose"+base+(f"Turn{heading%16}" if heading else ""))
    for kind, source in groups.items():
        lines.append(f"JumpIndex{kind}:")
        for height in range(max(h for h,_ in source)+1):
            closest = min(source, key=lambda entry: abs(height-entry[0]))[1]
            lines.append("        dw JumpPose"+closest)
    for name, (page, entries) in poses.items():
        lines.extend(("JumpPose"+name+":", f"        db {len(entries)},{page}"))
        lines.extend(f"        db {dy & 255},{index},{dx & 255}" for dy,index,dx in entries)
    (output / "jump_poses.inc").write_text("\n".join(lines)+"\n")
    print(f"Jump graphics: {len(ids)} patterns; largest pose uses {max(map(len,frames.values()))} SAT records")
    return 7 + len(ids)


def explosion_assets(output, palette):
    """Patterns 160..175, four original 32×32 poses split into 16×16 pieces."""
    raw = zlib.decompress((HERE/"recursos/explosion.zlib").read_bytes())
    colors = struct.unpack(">4096H",raw)
    inks = {color: (0 if color==65535 else min(range(1,16), key=lambda i: distance(color,palette[i])))
            for color in set(colors)}
    sheet = bytearray(2048)
    for frame in range(4):
        for y in range(32):
            for x in range(0,32,2):
                part=4*frame + 2*(y//16) + x//16
                addr=(y%16)*128 + part*8 + x%16//2
                i=frame*1024 + y*32 + x
                sheet[addr]=(inks[colors[i]]<<4) | inks[colors[i+1]]
    (output/"explosion.bin").write_bytes(sheet)


def weapon_patterns(output, sheet, palette, first_free):
    data = json.loads(zlib.decompress((HERE / "recursos/armamento.zlib").read_bytes()))
    layouts = []
    # Logical IDs are stable; pattern and piece counts can change when art changes.
    def pose(name, source=None, scale=1, mirror_x=False, mirror_y=False):
        layouts.append((name, source or name, scale, mirror_x, mirror_y))
    pose("Mount")
    pose("Shell")
    for i in range(3):
        pose("Blast"+str(i))
    for name, fx, fy in (("Left",False,False),("Right",True,False),
                         ("BackLeft",False,True),("BackRight",True,True)):
        pose("Frag"+name, "Fragment", mirror_x=fx, mirror_y=fy)
    for key in ("DropSpeed","DropJump","DropShield","DropCannon","Shield","ShieldFlash"):
        pose(key)
    pose("MountLeft", "MountTurn", mirror_x=True)
    pose("MountRight", "MountTurn")
    pose("ShellMedium", "Shell", 1.5)
    pose("ShellLarge", "Shell", 2)
    # The level-three blast expands, then contracts into the embers.
    for i, scale in enumerate((1.5, 1.5, 1.125)):
        pose("LargeBlast"+str(i), "Blast"+str(i), scale)

    drops = ("DropSpeed", "DropJump", "DropShield", "DropCannon")
    for suffix, scale in (("Mid", 1.25), ("High", 2)):
        for key in drops:
            pose(key+suffix, key, scale)

    # Patterns 0,1 hold the ground chassis and 4 the basic shot. All traffic
    # lives above 127. Slots 7..31 are available for the extra pickup sizes.
    free_ids = iter([*range(first_free, 128), 2, 3, 5, 6, *range(7, 32)])
    patterns = {}
    lines = []
    pieces = []
    for number,(name,source,scale,mx,my) in enumerate(layouts):
        pose_data = data[source]
        size = pose_data["size"]
        original = [c for c, in struct.iter_unpack(">H",bytes.fromhex(pose_data["pixels"]))]
        inks = {c: (0 if c==65535 else min(range(1,16),key=lambda i:distance(c,palette[i])))
                for c in set(original)}
        width = int(size*scale)
        image = []
        for y in range(width):
            sy = (width-1-y if my else y)*size//width
            for x in range(width):
                sx = (width-1-x if mx else x)*size//width
                image.append(inks[original[sy*size+sx]])
        ys = [y for y in range(width) if any(image[y*width:(y+1)*width])]
        entries = []
        for top in range(min(ys),max(ys)+1,16):
            occupied = [x for x in range(width) if any(image[y*width+x]
                        for y in range(top,min(top+16,width)))]
            if not occupied:
                continue
            for left in range(min(occupied),max(occupied)+1,16):
                tile = bytes(image[(top+y)*width+left+x] if top+y<width and left+x<width else 0
                             for y in range(16) for x in range(16))
                if not any(tile):
                    continue
                if tile not in patterns:
                    index = next(free_ids,None)
                    if index is None:
                        raise ValueError(f"Equipment sprite table exhausted at {name}")
                    patterns[tile] = index
                    for y in range(16):
                        start=2048*(index//16)+8*(index%16)+128*y
                        row=tile[y*16:y*16+16]
                        sheet[start:start+8]=bytes(16*a+b for a,b in zip(row[::2],row[1::2]))
                entries.append((top-width//2-1, patterns[tile], left-width//2))
        lines.append(f"WeaponPose{name} equ {number}")
        if name in {"Mount", "MountLeft", "MountRight", "Shield", "ShieldFlash"}:
            # Fitted equipment is always among the first SAT entries. Its single
            # pattern can be emitted directly without a bank change or room check.
            (dy, tile, dx), = entries
            lines.extend((f"{name}Tile equ {tile}", f"{name}DX equ {dx}", f"{name}DY equ {dy}"))
        pieces.append((name, entries))
    lines.append("WeaponArtTable:")
    lines.extend("        dw WeaponParts"+name for name,_ in pieces)
    for name, entries in pieces:
        lines.extend(("WeaponParts"+name+":", f"        db {len(entries)}"))
        lines.extend(f"        db {dy & 255},{index},{dx & 255}" for dy,index,dx in entries)
    (output/"weapon_poses.inc").write_text("\n".join(lines)+"\n")
    print(f"Equipment graphics: {len(patterns)} patterns, {max(len(e) for _,e in pieces)} SAT entries per effect")


def car_assets(output):
    scene = REFERENCE / "urbano"
    source = pixels(scene / "sprites.png")
    with (scene / "sprites.csv").open() as f:
        slots = {int(row["slot"]): row for row in csv.DictReader(f)}
    cars = []
    for slot in (139, 142):
        index = int(slots[slot]["celda_png"])
        bx, by = index % 8 * 64, index // 8 * 64
        cars.append([source[(by + 8 + x)*512 + bx + 31-y] for y in range(32) for x in range(16)])
    shot_index = int(slots[134]["celda_png"])
    assert int(slots[134]["patron"]) == 503
    bx, by = shot_index % 8 * 64, shot_index // 8 * 64
    shot = [source[(by + x)*512 + bx + 15-y] for y in range(16) for x in range(16)]
    histogram = Counter(c for shape in [*cars, shot] for c in shape if c >= 0)
    palette = quantize(histogram)
    # Sprite palette index zero is transparent. Keep opaque black in the other 15 colors.
    palette[min(range(1,16), key=lambda i: distance(0,palette[i]))] = 0
    inks = {c: min(range(1,16), key=lambda i: distance(c,palette[i])) for c in histogram}
    inks[-1] = 0
    sheet = bytearray(16384)
    for y in range(32):
        start = y % 16 * 128 + (y//16)*8
        row = cars[0][y*16:(y+1)*16]
        sheet[start:start+8] = bytes(16*inks[a]+inks[b] for a,b in zip(row[::2],row[1::2]))
    for y in range(16):
        row = shot[y*16:(y+1)*16]
        start = y*128 + 4*8
        sheet[start:start+8] = bytes(16*inks[a]+inks[b] for a,b in zip(row[::2],row[1::2]))
    explosion_assets(output, palette)
    first_free = jump_patterns(output, sheet, palette)
    weapon_patterns(output, sheet, palette, first_free)
    (output / "sprites.bin").write_bytes(sheet)
    return palette


def main():
    output = Path(sys.argv[1])
    output.mkdir(parents=True, exist_ok=True)
    cars = car_assets(output)
    title = title_assets(output)
    hud = [0, rgb555(8, 16, 24), rgb555(248, 248, 232)] + [0]*13
    for stage, name in enumerate(("clasificacion", "carrera", "fase3", "fase4", "fase5"), 1):
        suffix = str(stage) if stage != 1 else ""
        background = road_assets(output, name + ".zlib", suffix, "--sprite-hedges" not in sys.argv[2:])
        banks = background + cars + hud + title
        (output / f"palette{suffix}.bin").write_bytes(bytes(ch >> 3 for c in banks for ch in RGB[c]))


if __name__ == "__main__":
    main()
