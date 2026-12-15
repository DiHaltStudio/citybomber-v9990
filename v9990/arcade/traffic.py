"""Build continuous traffic tracks from the distance-sampled arcade SAT."""
import re
import struct
from pathlib import Path
from typing import NamedTuple


def straight_intervals(raw):
    """Cache one proven zero-response interval per 256x256 traffic page."""
    # The two halves of the native lookup directory occupy $8800..93ff
    # and $a800..b3ff. Use their padding for adjacent low/high X pages.
    data = bytearray(raw)
    if any(data[0x1400:0x1a00]):
        raise ValueError("The traffic directory overlaps the straight intervals")
    for strip in range(3):
        base = 0x1400 + strip * 512
        for y in range(256):
            columns = bytearray(32)
            for block in range(4):
                entry = 0x800 + strip * 1024 + y * 4 + block
                off = raw[entry] * 16384 + (raw[entry+0x2000] - 128) * 256
                if off < 16384 or off + 256 > len(raw):
                    raise ValueError("Invalid traffic page")
                for i, cell in enumerate(raw[off:off+256]):
                    columns[i % 32] |= cell
            spans = re.finditer(rb"\x00+", columns)
            start, end = max((m.span() for m in spans), key=lambda p:p[1]-p[0], default=(1, 1))
            data[base+y] = start * 8
            data[base+256+y] = end * 8 - 1
    return bytes(data)


class Car(NamedTuple):
    x: int
    y: int
    pose: int
    slot: int
    dx: int = 0
    dy: int = 6


def smooth_traffic(raw):
    if raw[:4] != b"CBT2" or (len(raw) - 4) % 32:
        raise ValueError("Expected CBT2 capture with eight 4-byte entries per mark")
    tracks = {}
    marks = []
    next_id = 1
    for offset in range(4, len(raw), 32):
        observed = [Car(*r) for r in struct.iter_unpack("4B", raw[offset:offset + 32]) if r[0]]
        # The arcade can move a car to another SAT slot. Match by position,
        # using the hardware slot to break ties among close candidates.
        pairs = []
        for track_id, previous in tracks.items():
            for index, car in enumerate(observed):
                dx, dy = abs(previous.x - car.x), abs(previous.y - car.y)
                if dx <= 20 and dy <= 32:
                    score = dx + dy + 3 * (previous.slot != car.slot)
                    pairs.append((score, track_id, index))
        found = {}
        used = set()
        for _, track_id, index in sorted(pairs):
            if track_id in found or index in used:
                continue
            car = observed[index]
            previous = tracks[track_id]
            found[track_id] = car._replace(dx=car.x - previous.x, dy=car.y - previous.y)
            used.add(index)
        for index, car in enumerate(observed):
            if index in used:
                continue
            while next_id in tracks or next_id in found:
                next_id = next_id % 255 + 1
            found[next_id] = car
            next_id = next_id % 255 + 1
        for track_id, car in tracks.items():
            if track_id in found:
                continue
            # Complete passes which the native SAT drops early. A later
            # observation may still reacquire this ID.
            dy = min(-4, car.dy) if car.dy < 0 else max(4, car.dy)
            x, y = car.x + car.dx, car.y + dy
            if -7 < x < 248 and 0 <= y < 232:
                found[track_id] = car._replace(x=max(1, x), y=y, dy=dy)
        if len(found) > 10:
            raise ValueError(f"More than ten simultaneous cars at mark {len(marks)}")
        tracks = found
        marks.append(found)

    result = bytearray()
    for index, current in enumerate(marks):
        following = marks[min(index + 1, len(marks) - 1)]
        for quarter in range(4):
            row = bytearray()
            for track_id, car in current.items():
                successor = following.get(track_id)
                dx = successor.x - car.x if successor else car.dx
                dy = successor.y - car.y if successor else car.dy
                x, y = car.x + dx * quarter // 4, car.y + dy * quarter // 4
                if 0 < x < 249 and 0 <= y < 232:
                    row.extend((x, y, car.pose, track_id))
            result.extend(row.ljust(64, b"\0"))
    return bytes(result)


def turn_patterns(out):
    resources = Path(__file__).resolve().parents[1] / "recursos"
    raw = (resources / "trafico_giros.bin").read_bytes()
    colors = list(struct.iter_unpack("3B", (out / "palette.bin").read_bytes()[48:96]))
    inks = [0]
    for value, in struct.iter_unpack(">H", raw[-30:]):
        rgb = tuple((value >> shift) & 31 for shift in (0, 5, 10))
        inks.append(min(range(1, 16), key=lambda i: sum((a - b) ** 2 for a, b in zip(rgb, colors[i]))))
    return sprite_sheet(raw, inks)


def sprite_sheet(raw, inks):
    sheet = bytearray(4096)
    for pose in range(8):
        native = raw[(pose % 4) * 512:(pose % 4 + 1) * 512]
        for y in range(32):
            for x in range(32):
                source = (31 - x if pose & 4 else x) * 32 + 31 - y
                ink = inks[(native[source // 2] >> (0 if source & 1 else 4)) & 15]
                tile = pose * 4 + (y // 16) * 2 + x // 16
                offset = 2048 * (tile // 16) + 8 * (tile % 16) + 128 * (y % 16) + (x % 16) // 2
                sheet[offset] |= ink << (0 if x & 1 else 4)
    return sheet

def rival_colors(out):
    """Two sprite sheets share two P1 palettes, covering four arcade liveries."""
    resources = Path(__file__).resolve().parents[1] / "recursos"
    raw = (resources / "trafico_giros.bin").read_bytes()
    words = struct.unpack(">64H", (resources / "paletas_rivales.bin").read_bytes())
    banks = [words[i:i + 16] for i in range(0, 64, 16)]

    def rgb(word):
        return tuple((word >> shift) & 31 for shift in (0, 5, 10))

    # Shared glass/chassis, then five paint shades for each of two liveries.
    palettes = []
    hud = (out / "palette.bin").read_bytes()[96:105]
    for first, second in ((banks[0], banks[2]), (banks[1], banks[3])):
        colors = list(struct.iter_unpack("3B", hud))
        colors += [rgb(first[i]) for i in (3, 4, 8)]
        for bank in (first, second):
            colors += [rgb(bank[i]) for i in (9, 10, 11, 13, 15)]
        palettes.append(colors)
    sheets = bytearray()
    for group, pair in enumerate((banks[:2], banks[2:])):
        inks = [0]
        for ink in range(1, 16):
            # Choose the same pattern index for each member of this pair.
            choices = list(range(1, 6)) + list(range(6 + group*5, 11 + group*5))
            def error(index):
                return sum((a-b)**2 for bank, palette in zip(pair, palettes)
                           for a,b in zip(rgb(bank[ink]), palette[index]))
            inks.append(min(choices, key=error))
        sheets.extend(sprite_sheet(raw, inks))
    colors = bytes(channel for palette in palettes for color in palette for channel in color)
    return sheets, colors
