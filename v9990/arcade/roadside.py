"""Pack the trees and page the infrequent high-jump poses in V9990 RAM."""
import struct
import zlib


def extract_trees(low, capture, resources):
    dump = next(capture.glob("stage2-00000-*.bin")).read_bytes()
    raw = bytearray(dump[98*512:103*512])
    raw.extend(dump[69632+12*64+1:69632+13*64:2])
    for stage in (2,5):
        pointer, = struct.unpack_from(">I",low,0xee0e+8*(stage-1))
        coords=[]
        while True:
            y,x,kind,_=struct.unpack_from(">4H",low,pointer)
            if y==65535:
                break
            if kind==0x0404:
                coords.append((y,x))
            pointer+=8
        raw.extend(struct.pack("<H",len(coords)))
        for y,x in coords:
            raw.extend(struct.pack("<HH",y,x))
    (resources/"arboles.zlib").write_bytes(zlib.compress(raw,9))
    # $3C0A addresses each 32x32 four-bit collision mask around its centre.
    # Only the nonzero test matters to the tree. Preserve the arcade's odd-X
    # high nibble and negative offsets instead of deriving masks from the art.
    masks = bytearray()
    for pose in (0,1,2,3,0,15,14,13):
        centre, = struct.unpack_from(">I",low,0x3d2e+4*pose)
        for dy in range(-16,16):
            row = [0,0,0,0]
            for dx in range(-16,16):
                pair = low[centre+dy*16+dx//2]
                value = (pair>>4) if dx&1 else (pair&15)
                if value:
                    x = dx+16
                    row[x//8] |= 1<<(x%8)
            masks.extend(row)
    (resources/"arbol-contacto.zlib").write_bytes(zlib.compress(masks,9))


def tileput(sheet,index,tile):
    start = index//16*2048 + index%16*8
    for y in range(16):
        sheet[start+y*128:start+y*128+8] = tile[y*8:y*8+8]


def tree_positions(raw):
    offset = 2592  # five 32x32 four-bit poses, then their 16-color palette
    for stage in (2, 5):
        count, = struct.unpack_from("<H", raw, offset)
        offset += 2
        end = offset + 4 * count
        yield stage, list(struct.iter_unpack("<HH", raw[offset:end]))
        offset = end
    if offset != len(raw):
        raise ValueError("Trailing tree descriptors")


def tree_ink(source, pose, x, y):
    pixel = 32 * x + 31 - y
    packed = source[pose * 512 + pixel // 2]
    return packed & 15 if pixel & 1 else packed >> 4


def hedge_scenery(raw, resources, tiles, world, stage):
    """Composite isolated tile footprints in dense groups of hedges on grass."""
    from .world_ground import material_rows

    positions = dict(tree_positions(raw))[stage]
    materials, mixed = material_rows(resources, stage)

    def material_at(x, y):
        tile = materials[y // 8][x // 8]
        return tile if tile < 16 else mixed[tile][(y % 8) * 8 + x % 8]

    colors = struct.unpack_from(">16H", raw, 2560)
    scenery = []
    cells = {}
    for y, x in positions:
        neighbors = sum(abs(other_y - y) <= 128 for other_y, _ in positions)
        if neighbors < 10 or (x | y) & 7 or any(abs(x-seam)<16 for seam in (256,512)):
            continue
        if any((y, x) != (oy, ox) and abs(y-oy)<32 and abs(x-ox)<32
               for oy, ox in positions):
            continue
        if not (32 <= x < len(world[0])*8 - 32 and 32 <= y < len(world)*8 - 32):
            continue
        if any(material_at(x + dx, y + dy) != 1
               for dx in (-32, 0, 32) for dy in (-32, 0, 32)):
            continue
        scenery.append((y, x))
        for py in range(32):
            row, sub_y = divmod(y + 15 - py, 8)
            for px in range(32):
                ink = tree_ink(raw, 0, px, py)
                if ink == 0:
                    continue
                col, sub_x = divmod(x - 16 + px, 8)
                key = row, col
                if key not in cells:
                    cells[key] = list(tiles[world[row][col]])
                cells[key][(7 - sub_y)*8 + sub_x] = colors[ink] & 32767

    edited_rows = {}
    for (row, col), pixels in cells.items():
        if row not in edited_rows:
            edited_rows[row] = list(world[row])
        edited_rows[row][col] = len(tiles)
        tiles.append(tuple(pixels))
    for row, values in edited_rows.items():
        world[row] = values
    return scenery


def pack_roadside(out, place, resources):
    base = (out/"sprites.bin").read_bytes()
    traffic = zlib.decompress((resources/"arbol-contacto.zlib").read_bytes())
    if len(traffic)!=8*32*4:
        raise ValueError("Incomplete native traffic collision masks")
    (out/"tree-hitmask.bin").write_bytes(traffic)
    place("JumpCache", (out / "jump-cache.bin").read_bytes())
    place("SteerCache", (out / "chassis-pages.bin").read_bytes())
    place("PlayerOriginal",base[0x1000:0x3000])
    raw = zlib.decompress((resources/"arboles.zlib").read_bytes())
    inks_native=[tuple((word>>n)&31 for n in (0,5,10)) for word, in struct.iter_unpack(">H",raw[2560:2592])]
    for stage, positions in tree_positions(raw):
        scenery = set(struct.iter_unpack("<HH", (out/f"hedge{stage}-positions.bin").read_bytes()))
        # The spawner lives in ActorLogicBank. Its lookup is consequently
        # assembled in this bank, leaving the active Z80 window untouched.
        active = (struct.pack("<HH", y, x) for y, x in positions
                  if (y, x) not in scenery)
        (out/f"tree{stage}.bin").write_bytes(b"".join(active) + b"\xff\xff")
    cars=(resources/"actor07-tiles.bin").read_bytes()
    if len(cars)!=21*128:
        raise ValueError("Expected 21 P1 tiles for the dark traffic car")
    for stage in (2,4,5):
        sheet=bytearray(base[0x1800:0x3000])
        if stage!=4:
            palettes = (out/f"palette{stage}.bin").read_bytes()[:96]+(out/"rival_colors.bin").read_bytes()
            source=raw[:2560]
            counts=[0]*16
            for value in source:
                counts[value>>4]+=1
                counts[value&15]+=1
            options=[]
            for bank in range(4):
                colors=list(struct.iter_unpack("3B",palettes[48*bank:48*bank+48]))
                ids=[0]
                error=0
                for i,rgb in enumerate(inks_native[1:],1):
                    scores=[sum(w*(a-b)**2 for w,a,b in zip((2,4,1),rgb,c)) for c in colors]
                    k=min(range(1,16),key=scores.__getitem__)
                    ids.append(k)
                    error+=counts[i]*scores[k]
                options.append((error,bank,ids))
            _,bank,ids=min(options)
            (out/f"tree{stage}color.bin").write_bytes(bytes([bank*64]))
            for n in range(5):
                for q in range(4):
                    out_tile=[]
                    for y in range(16):
                        for x in range(16):
                            u=(q%2)*16+x
                            v=(q//2)*16+y
                            out_tile.append(ids[tree_ink(source, n, u, v)])
                    # The ranch reserves the whole 64..79 row for rotor DMA.
                    number = 32+q if stage==5 and n==4 else 4*n+q
                    tileput(sheet,number,bytes(a<<4|b for a,b in zip(out_tile[::2],out_tile[1::2])))
        if stage==5:
            ordnance = (out/"ranch_ordnance.bin").read_bytes()
            for y in range(16):
                start = 0x1000 + y*128 + 4*8  # patterns 84..88
                sheet[start:start+40] = ordnance[y*40:(y+1)*40]
        if stage in (2,4):
            for i in range(21):
                tileput(sheet,20+i,cars[i*128:(i+1)*128])
        if stage==4:
            trap = (resources/"actor07-trampa.bin").read_bytes()
            if len(trap)!=512:
                raise ValueError("Expected four tiles for the pursuit car's road trap")
            for i in range(4):
                tileput(sheet,i,trap[i*128:(i+1)*128])
            shell = (resources/"actor07-obus.bin").read_bytes()
            if len(shell)!=9*128:
                raise ValueError("Expected nine tiles for three sizes of the pursuit car shell")
            for i in range(9):
                tileput(sheet,4+i,shell[i*128:(i+1)*128])
            (out/"road4-actor-patterns.bin").write_bytes(sheet)
        place(f"RoadActors{stage}",sheet)
