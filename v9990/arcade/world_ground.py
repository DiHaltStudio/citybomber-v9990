"""Pack the tile material indices and pixel masks addressed by the fixed Z80 code."""
import re
import struct
import zlib

BANK = 16384


def read_ground(resources, stage):
    raw = zlib.decompress((resources / f"terreno{stage}.zlib").read_bytes())
    ground_len, pixel_len = struct.unpack_from("<HH", raw)
    ground_end = 4 + ground_len
    face_start = ground_end + pixel_len
    return raw[4:ground_end], raw[ground_end:face_start], raw[face_start:]


def pack_world_ground(place, resources, stage, suffix):
    ground, pixels, faces = read_ground(resources, stage)
    if stage == 4:
        # The upper part of the mixed-pixel bank is free. Keep all existing
        # material addresses and the following face bank at their old offsets.
        if len(pixels) > 0x1000:
            raise ValueError("Volcano pixel masks overlap the cliff limits")
        pixels = pixels.ljust(0x1000, b"\0") + cliff_limits(resources)
    if max(map(len, (ground, pixels, faces))) > BANK:
        raise ValueError(f"Geometry for stage {stage} exceeds its bank")
    place("Ground" + suffix, ground.ljust(BANK, b"\0") + pixels, True, descriptors=False)
    place("Face" + suffix, faces, True, descriptors=False)
    if stage == 4:
        place("VolcSurface", stone_surfaces(resources), True, descriptors=False)


def cliff_limits(resources):
    """Two tile columns per 8px row before the lava, addressed at $9000."""
    rows, masks = material_rows(resources, 4)
    limits = bytearray()
    # Follow the continuous road from X=384. Zero-filled unused sections
    # outside the map also read as asphalt, so never search from the edges.
    # Mixed asphalt/grass is still a full safe tile. A mixed tile with
    # a cliff or water pixel belongs to the corresponding edge instead.
    field = bytes(max(mask) for mask in masks).ljust(256, b"\xff")
    centre = 48
    for y, row in enumerate(rows[:0x6300 // 8]):
        surface = row.translate(field)
        lane = next((m for m in re.finditer(rb"[\x00-\x04]{5,}", surface)
                     if m.start() <= centre < m.end()), None)
        if lane is None:
            raise ValueError(f"Lost the volcano road at Y={y*8}")
        left, right = lane.span()
        if left and right < len(row):
            centre = (left + right) // 2

        # Type 8 limits pursuit AI only. Leave lava and other destructive
        # terrain to their ordinary collision handlers for both vehicles.
        for column, limit, default in ((left-1, left, 0), (right, right, 96)):
            tile = surface[column] if 0 <= column < len(row) else 0
            limits.append({5: limit, 8: limit | 128}.get(tile, default))
    return limits


def stone_surfaces(resources):
    """All emitted stones occupy Y=$6000..$97ff. Three row directories share one bank."""
    rows, _ = material_rows(resources,4)
    patterns = {}
    directory = bytearray()
    for x in (0,32,64):
        slab = bytearray()
        for row in rows[0x6000//8:]:
            # Cell IDs 0..14 are uniform. The remaining code asks WorldMaterial
            # for the true value at this pixel, including uniform material 15.
            line = bytes(min(15,a) | min(15,b)<<4 for a,b in
                         zip(row[x:x+32:2],row[x+1:x+32:2]))
            pointer = patterns.setdefault(line,0xb000+16*len(patterns))
            slab.extend(struct.pack("<H",pointer))
        if len(slab)>0x1000:
            raise ValueError("Volcano surface directory exceeds its 4 KiB slot")
        directory.extend(slab.ljust(0x1000,b"\0"))
    if len(patterns)>256:
        raise ValueError("Volcano fast surface dictionary exceeds one bank")
    return directory + b"".join(patterns)


def material_rows(resources, stage):
    """Expand tile IDs and their 8x8 materials for the traffic and grass compilers."""
    ground, pixels, _ = read_ground(resources, stage)
    width = 32 if stage == 3 else 96
    # The final directory entries are valid for the 256px look-ahead past each gate.
    height = (0x7f00,0x7300,0x3200,0x9700,0x9900)[stage-1]//8 + 32
    rows = []
    for y in range(height):
        ptr, = struct.unpack_from("<H", ground, 2*(y//4))
        start = ptr-0x8000
        row = bytearray()
        for block in ground[start:start+width//4]:
            offset = 0x3000+16*block+4*(y%4)
            row.extend(ground[offset:offset+4])
        rows.append(row)
    return rows, [pixels[i:i+64] for i in range(0,len(pixels),64)]
