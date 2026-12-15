"""Translate the shared helicopter, its shadow, bomb and crater for three courses."""
import struct
import zlib


def extract_helicopter(capture, output):
    def native_patterns(dump, rotor, crater, shadow, flame):
        data = (dump[rotor*512:(rotor+16)*512] + dump[507*128:508*128]
                + dump[crater*512:(crater+1)*512] + dump[shadow*512:(shadow+1)*512])
        for bank in (4, 10):
            data += dump[69632+bank*64+1:69632+(bank+1)*64:2]
        # $182BE selects the two exhaust flames. The common $18254 table
        # selects four consecutive wreck characters at native zoom divisor 96.
        return (data + dump[flame*512:(flame+2)*512] + dump[90*512:94*512]
                + dump[69633:69696:2])

    dump = next(capture.glob("stage3-00000-*.bin")).read_bytes()
    patterns = native_patterns(dump, 40, 105, 103, 98)
    # The 68000 changes descriptor numbers when the course bank moves the
    # source patterns. Check the graphics and native inks from each snapshot.
    for stage, rotor, crater, shadow, flame in ((1,64,105,103,98),(5,40,107,105,103)):
        other = next(capture.glob(f"stage{stage}-00000-*.bin"),None)
        if other and native_patterns(other.read_bytes(),rotor,crater,shadow,flame)!=patterns:
            raise ValueError(f"Different helicopter graphics in course {stage}")
    (output / "helicoptero.zlib").write_bytes(zlib.compress(patterns, 9))


def pack_helicopter(out, place, resources, blue_turns, rivals):
    raw = zlib.decompress((resources / "helicoptero.zlib").read_bytes())
    if len(raw) != 12512:
        raise ValueError("Incomplete original helicopter patterns")
    flame, wreck, wreck_colors = raw[9408:10432], raw[10432:12480], raw[12480:]
    raw = raw[:9408]
    banks = (out / "palette3.bin").read_bytes()[:96] + (out / "rival_colors.bin").read_bytes()
    palettes = [list(struct.iter_unpack("3B", banks[i:i+48])) for i in range(0,192,48)]

    def lookup(colors, pattern):
        weights = [0]*16
        for pair in pattern:
            weights[pair>>4] += 1
            weights[pair&15] += 1
        scores = []
        for bank, palette in enumerate(palettes):
            inks = [0]
            score = 0
            for ink,(word,) in enumerate(struct.iter_unpack(">H", colors[2:]),1):
                rgb = [(word>>n)&31 for n in (0,5,10)]
                errors = [sum(w*(c-d)**2 for w,c,d in zip((2,4,1),rgb,p)) for p in palette]
                index = min(range(1,16),key=errors.__getitem__)
                inks.append(index)
                score += weights[ink]*errors[index]
            scores.append((score,bank,inks))
        _,bank,inks = min(scores)
        return bank*64,inks

    heli_attr,heli_inks = lookup(raw[-64:-32],raw[:8192])
    bomb_attr,bomb_inks = lookup(raw[-32:],raw[8192:-64])

    def pixel(pattern,size,x,y,inks):
        native = x*size + size-1-y
        pair = pattern[native//2]
        return inks[(pair&15) if native&1 else (pair>>4)]

    def tile(sheet, index, pixels):
        for y in range(16):
            row = pixels[y*16:y*16+16]
            at = y*128+index*8
            sheet[at:at+8] = bytes((a<<4)|b for a,b in zip(row[::2],row[1::2]))

    bomb = [pixel(raw[8192:8320],16,x,y,bomb_inks) for y in range(16) for x in range(16)]
    common = bytearray(0x7800)
    for at,src in ((0,(out/"sprites.bin").read_bytes()), (0x4000,blue_turns),
                   (0x5000,(out/"explosion.bin").read_bytes()), (0x5800,rivals)):
        common[at:at+len(src)] = src
    alternates = bytearray()
    definitions = []
    ranch_rows = bytearray()
    pictures = []
    for pose in range(4):
        parts = []
        grid = bytearray(2048)
        # The rotor's diagonal blades leave large gaps. Trim each horizontal
        # strip separately to free four tiles for the original 32px crater.
        picture = []
        for y in range(64):
            for x in range(64):
                index = pose*4 + (y//32)*2 + x//32
                pattern = raw[index*512:(index+1)*512]
                picture.append(pixel(pattern,32,x%32,y%32,heli_inks))
        pictures.append(picture)
        def strips(top):
            cells = []
            for y in range(top,64,16):
                columns = [x for x in range(64) if any(picture[yy*64+x]
                           for yy in range(max(0,y),min(y+16,64)))]
                while columns:
                    x = columns[0]
                    cells.append((x,y))
                    columns = [xx for xx in columns if xx>=x+16]
            return cells
        options = [strips(top) for top in range(0,-16,-1)]
        cells = min(options,key=len)
        if len(cells)>11:
            raise ValueError("Helicopter and bomb sprites exceed the sixteen reserved slots")
        for index,(left,top) in enumerate(cells):
            pixels = [picture[y*64+x] if 0<=y<64 and x<64 else 0
                      for y in range(top,top+16) for x in range(left,left+16)]
            tile(grid,index,pixels)
            parts.extend((left,top&255,240+index))
        # $17FA4 alternates the shadow every other frame. The native dark
        # silhouette is 11x26 opaque pixels. Sample its height into one tile.
        if pose & 1:
            if len(cells)>10:
                raise ValueError("Shadow would overwrite a rotor piece")
            shade = [pixel(raw[8832:9344],32,x+8,4+26*y//16,bomb_inks)
                     for y in range(16) for x in range(16)]
            tile(grid,10,shade)
        tile(grid,11,bomb)
        for i in range(4):
            pixels = [pixel(raw[8320:8832],32,(i%2)*16+x,(i//2)*16+y,bomb_inks)
                      for y in range(16) for x in range(16)]
            tile(grid,12+i,pixels)
        definitions.append((251,parts))
        ranch_rows.extend(grid)
        if pose == 3:
            place("HeliLast",grid)
        else:
            alternates.extend(common)
            alternates.extend(grid)
    place("HeliSheets",alternates)
    place("RanchRotor",ranch_rows)
    # The ranch needs these five tiles during both normal and burning flight.
    # RoadActors5 installs them in 84..88 beyond the DMA destination.
    (out/"ranch_ordnance.bin").write_bytes(b"".join(
        grid[y*128+11*8:(y+1)*128] for y in range(16)))
    lines=[f"HeliPalette equ {heli_attr}",f"BombPalette equ {bomb_attr}","HeliPoses:"]
    lines.append("        dw "+",".join(f"HeliPose{i}" for i in range(4)))
    for i,(bomb_id,parts) in enumerate(definitions):
        lines.extend((f"HeliPose{i}:", "        db "+",".join(map(str,[bomb_id,len(parts)//3]+parts))))
    (out/"heli_poses.inc").write_text("\n".join(lines)+"\n")

    # The SAT recorded at MAME frame 3740 places the flame behind the
    # lower-left quadrant. That quadrant and the flame share native palette 4.
    # Their eight-pixel vertical separation includes the previous tick of
    # projection at road speed. V9990 sprites have no hardware zoom.
    def stamp(image, source, original, size, left, top):
        for y in range(size):
            for x in range(size):
                ink = source[(y*original//size)*original + x*original//size]
                if ink:
                    image[left+x,top+y] = ink

    def crash_row(image, attr):
        # Reuse the strip arrangement requiring the fewest sprite slots.
        # The ranch keeps its live bomb/crater at 84..88 so every slot in
        # the 64..79 window can hold the larger close-up silhouette.
        ymin, ymax = min(y for x,y in image), max(y for x,y in image)
        def strips(start):
            cells = []
            for y in range(start,ymax+1,16):
                columns = sorted({x for x,yy in image if y <= yy < y+16})
                while columns:
                    left = columns[0]
                    cells.append((left,y))
                    columns = [x for x in columns if x >= left+16]
            return cells
        cells = min((strips(ymin-k) for k in range(16)), key=len)
        if len(cells)>16:
            raise ValueError(f"{len(cells)} helicopter wreck pieces exceed slots 64..79")
        grid = bytearray(2048)
        parts = [len(cells), attr]
        for n,(left,top) in enumerate(cells):
            pixels = [image.get((left+x,top+y),0) for y in range(16) for x in range(16)]
            tile(grid,n,pixels)
            parts.extend((left&255,(top-1)&255))  # V9990 SAT Y = display Y minus one
        return grid,parts

    frames = []
    for size in (78,60,44):
        for pose in range(4):
            for flicker in range(2):
                src = flame[flicker*512:(flicker+1)*512]
                fire = [pixel(src,32,x,y,heli_inks) for y in range(32) for x in range(32)]
                image = {}
                stamp(image,fire,32,size//2,1-size//2,8)
                stamp(image,pictures[pose],64,size,-size//2,-size//2)
                frames.append(crash_row(image,heli_attr))
    wreck_attr,wreck_inks = lookup(wreck_colors,wreck)
    for n in range(4):
        src = wreck[n*512:(n+1)*512]
        blast = [pixel(src,32,x,y,wreck_inks) for y in range(32) for x in range(32)]
        image = {}
        stamp(image,blast,32,43,-21,-21)
        frames.append(crash_row(image,wreck_attr))

    # These VRAM windows stay free in all three helicopter courses, even
    # with the airport's patterns already resident from $10000 in the ranch.
    for stage in ("","3","5"):
        if (out/f"road{stage}.bin").stat().st_size>0x8000:
            raise ValueError("Road overlaps the first helicopter fall cache")
    place("HeliFallLow",b"".join(row for row,_ in frames[:16]))
    place("HeliFallHigh",b"".join(row for row,_ in frames[16:]))
    indices = ["HeliFallPoses:", "        dw "+",".join(f"HeliFallPose{i}" for i in range(len(frames)))]
    for i,(_,parts) in enumerate(frames):
        indices.extend((f"HeliFallPose{i}:", "        db "+",".join(map(str,parts))))
    (out/"heli_fall_poses.inc").write_text("\n".join(indices)+"\n")
