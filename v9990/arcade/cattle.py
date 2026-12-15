"""Convert the World-set herd descriptors and cow character RAM to P1 sprites."""
import struct
import zlib
from pathlib import Path


def extract_cattle(capture, low, output):
    # The original loads the whole herd sheet before the fifth start and
    # replaces it during the ending. The 68000 reads the herd at $1C0B0.
    dump = next(capture.glob("stage5-00000-*.bin")).read_bytes()
    graphics = dump[144*128:156*128]
    palette = dump[69632+14*64+1:69632+15*64:2]
    end = 0x1c0b0
    while low[end:end+2] != b"\xff\xff":
        end += 8
    data = graphics + palette + low[0x1c070:end+2]
    (output / "vacas.zlib").write_bytes(zlib.compress(data, 9))


def pack_cattle(out, place, resources):
    data = zlib.decompress((resources / "vacas.zlib").read_bytes())
    patterns, colors = data[:1536], data[1536:1568]
    animation = struct.unpack_from(">32H", data, 1568)
    herd = list(struct.iter_unpack(">4H", data[1632:-2]))
    if data[-2:] != b"\xff\xff" or len(herd) != 357:
        raise ValueError("Incomplete cow spawn table")
    palette = list(struct.iter_unpack("BBB", (out / "palette5.bin").read_bytes()[:48]))
    inks=[0]
    for (color,) in struct.iter_unpack(">H", colors[2:]):
        rgb=[(color>>shift)&31 for shift in (0,5,10)]
        inks.append(min(range(1,16), key=lambda i:sum(w*(c-v)**2 for w,c,v in zip((2,4,1),rgb,palette[i]))))
    def shape(desc):
        native = (desc>>8)//2 - 16
        if not 0 <= native < 12:
            raise ValueError(f"Unknown cow descriptor {desc:04x}")
        art = patterns[128*native:128*(native+1)]
        pixels=[]
        for y in range(16):
            for x in range(16):
                sy=15-x if desc&32 else x
                sx=y if desc&1 else 15-y
                value=art[sy*8+sx//2]
                pixels.append(inks[value & 15 if sx&1 else value>>4])
        return bytes(pixels)

    # The fifth course has no tall-grass cells. Its sixteen sprite slots
    # can hold every standing silhouette plus representative walking steps.
    standing = list(dict.fromkeys(shape(r[2]) for r in herd))
    steps = [shape(d) for d in animation]
    sheet = list(standing)
    def error(a,b):
        return sum(4 if (p==0)!=(q==0) else int(p!=q) for p,q in zip(a,b))
    while len(sheet) < 16:
        choices = [s for s in steps if s not in sheet]
        if not choices:
            break
        sheet.append(max(choices, key=lambda s:min(error(s,t) for t in sheet)))
    def pattern_id(shape):
        return 240+min(range(len(sheet)),key=lambda i:error(shape,sheet[i]))
    vram=bytearray(2048)
    for i,tile in enumerate(sheet):
        for y in range(16):
            line=tile[y*16:y*16+16]
            pos=128*y+8*i
            vram[pos:pos+8]=bytes((a<<4)|b for a,b in zip(line[::2],line[1::2]))
    place("CowChars", vram)
    records=bytearray()
    for y,x,desc,direction in herd:
        records.extend(struct.pack("<HHBB",y,x,direction>>12,pattern_id(shape(desc))))
    records.extend(b"\xff\xff")
    place("Herd",records,True)
    (out / "cow_steps.bin").write_bytes(bytes(pattern_id(s) for s in steps))
