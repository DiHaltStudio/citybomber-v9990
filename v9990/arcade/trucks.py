"""Decode the city's articulated tanker from the World object RAM and event ROM."""
import struct
import zlib

from roadside import tileput


def extract_trucks(low, capture, output):
    # The city object bank is resident from the beginning of qualification.
    dump = next(capture.glob("stage1-00000-*.bin")).read_bytes()
    art = bytearray(dump[100*512:103*512])
    for bank in (11, 14):
        art.extend(dump[69632+bank*64+1:69632+(bank+1)*64:2])
    events = []
    for side, pointer in enumerate(struct.unpack_from(">2I", low, 0xee0e)):
        while True:
            y, x, command, driver, _ = struct.unpack_from(">HHBBH", low, pointer)
            if y == 65535:
                break
            if command == 7:  # $ECA4: cab and linked $02 trailer sections
                speed, = struct.unpack_from(">H", low, 0xed3e+2*driver)
                switch, lane = struct.unpack_from(">2H", low, 0xf23c+4*driver)
                events.append((y+(64 if side else -336), y, (x+8)&0xfff0, speed, switch, lane))
            pointer += 8
    for event in sorted(events):
        art.extend(struct.pack("<6H", *event))
    (output / "camiones.zlib").write_bytes(zlib.compress(art, 9))


def pack_trucks(out, resources, rival_palettes):
    raw = zlib.decompress((resources / "camiones.zlib").read_bytes())
    if len(raw) != 1536+64+5*12:
        raise ValueError("Expected three tanker sections, two palettes and five events")
    palettes = (out / "palette.bin").read_bytes()[:96] + rival_palettes
    path = out / "sprites.bin"
    sheet = bytearray(path.read_bytes())
    attrs = []
    for damaged, pattern in enumerate((raw[:1536], raw[:512])):
        counts = [0]*16
        for pair in pattern:
            counts[pair >> 4] += 1
            counts[pair & 15] += 1
        native = raw[1536+32*damaged:1568+32*damaged]
        options = []
        for bank in range(4):
            palette = list(struct.iter_unpack("3B", palettes[48*bank:48*(bank+1)]))
            error, inks = 0, [0]
            for i, (word,) in enumerate(struct.iter_unpack(">H", native[2:]), 1):
                rgb = [(word >> n) & 31 for n in (0,5,10)]
                errors = [sum(w*(a-b)**2 for w,a,b in zip((2,4,1), rgb, color)) for color in palette]
                index = min(range(1,16), key=errors.__getitem__)
                inks.append(index)
                error += counts[i]*errors[index]
            options.append((error, bank, inks))
        _, bank, inks = min(options)
        attrs.append(bank*64)
        for part in range(len(pattern)//512):
            for quadrant in range(4):
                pixels = []
                for y in range(16):
                    for x in range(16):
                        i = ((quadrant%2)*16+x)*32+31-(quadrant//2)*16-y
                        value = pattern[part*512+i//2]
                        pixels.append(inks[value&15 if i&1 else value>>4])
                tile = bytes(a<<4|b for a,b in zip(pixels[::2],pixels[1::2]))
                tileput(sheet, 48+12*damaged+4*part+quadrant, tile)
    path.write_bytes(sheet)
    (out / "trucks.bin").write_bytes(raw[1600:] + b"\xff\xff")
    (out / "truck_color.inc").write_text(f"TruckColor equ {attrs[0]}\nTruckFlash equ {attrs[1]}\n")
