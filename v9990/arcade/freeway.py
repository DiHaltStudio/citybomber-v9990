"""Resident P1 traffic patterns and the World-set freeway depth profile."""
from bisect import bisect_right

from police import pack_police


def traffic_picture(sheet, pose, size):
    """Read the P1 conversion of the original 32x32 character at pixel centres."""
    pixels = {}
    for y in range(size):
        for x in range(size):
            sx, sy = (32*x+16)//size, (32*y+16)//size
            tile = 4*pose + 2*(sy//16) + sx//16
            offset = 2048*(tile//16) + 8*(tile%16) + 128*(sy%16) + (sx%16)//2
            ink = (sheet[offset] >> (0 if sx&1 else 4)) & 15
            if ink:
                pixels[x-size//2, y-size//2] = ink
    return pixels


def pack_freeway(out, place, resources, blue, rivals):
    pack_police(out, resources)
    # $32000 is the burning rotor's window. 89..95 in the following row
    # are weapon patterns. Preserve these bytes in the preloaded overlay.
    stock = (out/'sprites.bin').read_bytes()
    atlas = bytearray(stock + blue)
    numbers = iter([*range(48,64), *range(80,89), *range(128,160)])
    tiles = {}
    lines = []
    sizes = (32,28,24,20,17)
    for group, sheet in enumerate((blue, rivals[:4096], rivals[4096:])):
        for size in sizes:
            # At the smallest scales alternate between the straight car and
            # left/right steering silhouettes. On the board the common
            # rolling chassis is 85; patrols have their own graphics.
            for pose in ((0,1,5) if size in (32,24,17) else (0,)):
                pixels = traffic_picture(sheet, pose, size)
                items = []
                for top in range(min(y for x,y in pixels),max(y for x,y in pixels)+1,16):
                    columns = sorted({x for x,y in pixels if top <= y < top+16})
                    while columns:
                        left = columns[0]
                        tile = bytes(pixels.get((left+x,top+y),0) for y in range(16) for x in range(16))
                        if tile not in tiles:
                            index = next(numbers, None)
                            if index is None:
                                raise ValueError("Freeway traffic overlaps the weapon or helicopter patterns")
                            tiles[tile] = index
                            for y in range(16):
                                addr = (index//16)*2048 + (index%16)*8 + y*128
                                row = tile[16*y:16*y+16]
                                atlas[addr:addr+8] = bytes(a*16+b for a,b in zip(row[::2],row[1::2]))
                        items.extend((top,tiles[tile],left))
                        columns = [x for x in columns if x >= left+16]
                lines.extend((f"FreewayCar{group}_{size}_{pose}:", "        db "+",".join(
                    str(value & 255) for value in [len(items)//3,*items])))
    pointers = ["FreewayCarPoses:"]
    for group in range(3):
        for size in sizes:
            tilt_size = min((32,24,17),key=lambda n:abs(n-size))
            pointers.append(f"        dw FreewayCar{group}_{size}_0,FreewayCar{group}_{tilt_size}_1,FreewayCar{group}_{tilt_size}_5")
    (out/"freeway_poses.inc").write_text("\n".join(pointers+lines)+"\n")
    place("Freeway48",atlas[0x1800:0x2000])
    place("Freeway80",atlas[0x2800:0x3000])
    place("Freeway128",atlas[0x4000:0x5000])
    place("FreewayPolice",(out/"police-sprites.bin").read_bytes())

    # $19FA60/$19E560, material 12. Each of these nine 384-pixel
    # sections repeats the same profile across every lane of the freeway.
    starts = (2560,4096,5376,5760,7424,9472,10496,11264,12288)
    boundaries = (32,64,88,104,120,136,144,240,248,264,280,296,320,352)
    levels = (0,1,2,3,4,5,6,7,6,5,4,3,2,1,0)
    # One row encodes sixteen 8-pixel samples in a 128-pixel world page.
    pages = [0]*104
    for start in starts:
        for i in range(3):
            pages[start//128+i] = (1+i)*16
    profile = [128]*16 + [128+16*levels[bisect_right(boundaries,y)] for y in range(0,384,8)]
    def db(values):
        return "        db "+",".join(map(str,values))
    zoom = ["FreewayPages:",db(pages),"FreewayLevels:",db(profile),"FreewayCentreCorrection:"]
    zoom.append(db([(4096 - 16*(32768//z))//256 for z in range(128,241,8)]))
    zoom.extend(("FreewayCentreQ8:", "        dw "+",".join(str(4096-16*(32768//z)) for z in range(128,241,8))))
    (out/"freeway_depth.inc").write_text("\n".join(zoom)+"\n")
