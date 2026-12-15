"""World-set Freeway patrols, native 32px characters 64..67 and palette 5."""
import struct
import zlib


def extract_police(capture, output):
    # The character numbers also occur on other stages with different art.
    frame = next(capture.glob("stage3-02051-*.bin"))
    dump = frame.read_bytes()
    chars = dump[64 * 512:68 * 512]
    palette = bytearray(dump[69633 + 5 * 64:69632 + 6 * 64:2])
    # Wheel colour 1 and beacon colour 2 are animated independently in $167FE/$16834.
    struct.pack_into(">2H", palette, 2, 0x4210, 4)
    (output / "policia.zlib").write_bytes(zlib.compress(chars + palette, 9))


def pack_police(out, resources):
    source = zlib.decompress((resources / "policia.zlib").read_bytes())
    if len(source) != 4 * 512 + 32:
        raise ValueError("Missing Freeway patrol characters or palette")
    # P1 palette 1 has the red for the lamp, black, three greys and blue glass.
    palette = list(struct.iter_unpack("3B", (out / "palette3.bin").read_bytes()[48:96]))

    def nearest(word):
        color = [(word >> shift) & 31 for shift in (0, 5, 10)]
        return min(range(1, 16), key=lambda i: sum(w * (a-b)**2
                   for w, a, b in zip((2, 4, 1), color, palette[i])))

    inks = [0] + [nearest(word) for word, in struct.iter_unpack(">H", source[-30:])]
    sheet = bytearray(8192)

    def write_tile(tile, pixels):
        for y in range(16):
            p = 2048 * (tile // 16) + 8 * (tile % 16) + 128 * y
            sheet[p:p+8] = bytes(16*a+b for a, b in zip(pixels[16*y:16*y+16:2],
                                                         pixels[16*y+1:16*y+16:2]))

    lamps = []
    lamp_tiles = {}
    for group, size in enumerate((32, 24, 18)):
        for pose, (code, mirror) in enumerate(((0, False), (1, False), (1, True),
                                               (3, False), (3, True))):
            art = source[code*512:(code+1)*512]
            picture = bytearray(1024)
            points = []
            offset = (32-size)//2
            for y in range(size):
                for x in range(size):
                    xx = (32*x+16)//size
                    yy = (32*y+16)//size
                    idx = (31-xx if mirror else xx)*32 + 31-yy
                    ink = (art[idx//2] >> (0 if idx&1 else 4)) & 15
                    picture[(y+offset)*32+x+offset] = inks[ink]
                    if ink == 2:
                        points.append((x+offset, y+offset))
            if not points:
                # The 3-pixel rotating lamp can fall between uniformly sampled
                # pixels. Preserve its centre with one explicitly covered pixel.
                xx = ((15, 14, 17, 12, 19)[pose]*size)//32 + offset
                yy = ((21 if pose<3 else 19)*size)//32 + offset
                points = [(xx, yy)]
                picture[yy*32+xx] = inks[2]
            left = min(x for x, _ in points)
            top = min(y for _, y in points)
            shape = tuple((x-left, y-top) for x,y in points)
            index = lamp_tiles.setdefault(shape, len(lamp_tiles))
            if index >= 4:
                raise ValueError("Patrol beacon needs more than four patterns")
            lamps.extend((left, top, 236+index))
            for q in range(4):
                xx,yy = 16*(q&1),16*(q//2)
                rows = b"".join(picture[32*y+xx:32*y+xx+16] for y in range(yy,yy+16))
                write_tile(20*group+4*pose+q, rows)
    for shape, index in lamp_tiles.items():
        tile = bytearray(256)
        for x,y in shape:
            tile[16*y+x] = nearest(30)
        write_tile(60+index, tile)
    (out / "police-sprites.bin").write_bytes(sheet)
    (out / "police_lamps.inc").write_text("PoliceLampOffsets:\n        db " +
                                           ",".join(map(str, lamps)) + "\n")
