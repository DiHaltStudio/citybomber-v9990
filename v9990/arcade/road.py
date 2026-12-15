"""Pack the 768-pixel course into the two 512x256 halves of P1 name table A."""
import struct
from collections import Counter

HALF_ROW = struct.Struct("<32H")
BANK_SIZE = 16384
PAGE_ROW_BYTES = 128
CACHE_ROWS = 256  # each patch encodes its cached row index in one byte


def page_rows(row):
    if len(row) == 32:
        middle = HALF_ROW.pack(*row)
        return (middle + middle,) * 2
    if len(row) != 96:
        raise ValueError(f"Unexpected road width: {len(row)}")
    west, middle, east = (HALF_ROW.pack(*row[x:x+32]) for x in (0, 32, 64))
    return west + middle, east + middle


def patches(before, after, refresh):
    # Consecutive runs cost one VRAM address setup. Keep short gaps inline.
    runs = []
    for pos in range(0, PAGE_ROW_BYTES, 4):
        if pos not in refresh and before[pos:pos+4] == after[pos:pos+4]:
            continue
        if runs and pos - runs[-1][1] < 12:
            runs[-1][1] = pos + 4
        else:
            runs.append([pos, pos + 4])
    return runs


def road_tables(output, suffix, rows, replaced_cells=None):
    initial = bytearray(8192)
    ring = [None] * 32
    changes = []
    savings = Counter()
    replaced_cells = replaced_cells or {}
    for y, row in enumerate(rows):
        pages = page_rows(row)
        slot = (25 - y) % 32
        previous = ring[slot]
        ring[slot] = pages
        if previous is None:
            for page, data in enumerate(pages):
                at = page * 4096 + slot * PAGE_ROW_BYTES
                initial[at:at+PAGE_ROW_BYTES] = data
            if y >= 26:
                changes.append(())
            continue
        update = []
        # A 256px course repeats across the horizontal plane. The renderer
        # always wraps it inside the upper 256px of the name table.
        first_page = 1 if len(row) == 32 else 0
        for page, (before, after) in enumerate(zip(previous, pages)):
            if page < first_page:
                update.append((after, [], 0))
                continue
            # A destroyed prop may have changed the old VRAM row. Refresh
            # its cells even when two successive props share a tile ID.
            refresh = set()
            for cell in replaced_cells.get(y-32, ()):
                if 32 <= cell < 64 or cell//32 == page*2:
                    col = 32 + cell%32 if 32 <= cell < 64 else cell%32
                    refresh.add((2*col) & ~3)
            runs = patches(before, after, refresh)
            # Equivalent bytes including the CPU cost of each port setup.
            cost = sum(end - start + 10 for start, end in runs)
            if cost >= 48:
                savings[after] += cost - 32
            update.append((after, runs, cost))
        changes.append(update)

    # Store expensive recurring rows once in ROM. A patch can replace one
    # whole row directly and still update short spans of the other half.
    cache = {row: i for i, (row, _) in enumerate(savings.most_common(CACHE_ROWS))}
    order = bytearray()
    programs = bytearray()
    addresses = {}
    for update in changes:
        program = bytearray()
        candidates = [(cost, page) for page, (row, _, cost) in enumerate(update)
                      if cost >= 48 and row in cache]
        copy_page = max(candidates)[1] if candidates else None
        if copy_page is not None:
            program.extend((253 + copy_page, cache[update[copy_page][0]]))
        for page, (row, runs, _) in enumerate(update):
            if page != copy_page:
                for start, end in runs:
                    program.extend((page * 128 + start, end - start))
                    program.extend(row[start:end])
        if not program:
            order.extend(bytes(4))
            continue
        program.append(255)
        key = bytes(program)
        if key not in addresses:
            pos = len(programs)
            if pos % BANK_SIZE + len(key) > BANK_SIZE:
                programs.extend(bytes(-pos % BANK_SIZE))
                pos = len(programs)
            addresses[key] = struct.pack("<HBB", 0x8000 + pos % BANK_SIZE, pos // BANK_SIZE, 0)
            programs.extend(key)
        order.extend(addresses[key])

    if len(order) > 2 * BANK_SIZE:
        raise ValueError("The road row index exceeds its two-bank Z80 window")
    (output / f"map{suffix}.bin").write_bytes(initial)
    (output / f"order{suffix}.bin").write_bytes(order)
    (output / f"rows{suffix}.bin").write_bytes(programs)
    (output / f"roadcache{suffix}.bin").write_bytes(b"".join(cache))
