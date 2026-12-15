"""Pack the DiHalt Studio B1 picture and its YMF278B VGM from Xybots BP6."""
import struct
import subprocess


def pack_studio(out, place, resources):
    source = resources / "estudio"
    # Xybots numbers colours in first-pixel order. The first is also the border.
    rgb = subprocess.check_output(["ffmpeg", "-v", "error", "-i", str(source/"logo.png"),
                                   "-frames:v", "1", "-f", "rawvideo", "-pix_fmt", "rgb24", "-"])
    pixels = list(struct.iter_unpack("3B", rgb))
    colors = dict.fromkeys(pixels)
    if len(pixels) != 256*212 or len(colors) > 16:
        raise ValueError("The DiHalt Studio B1 picture must be 256x212 in at most 16 colours")
    inks = {color: index for index, color in enumerate(colors)}
    image = bytes(inks[a]<<4 | inks[b] for a,b in zip(pixels[::2],pixels[1::2]))
    palette = bytes(round(v*31/255) for color in colors for v in color).ljust(48, b"\0")
    (out/"studio-palette.bin").write_bytes(palette)

    vgm = (source/"dihalt34.vgm").read_bytes()
    if (vgm[:4] != b"Vgm " or struct.unpack_from("<I",vgm,0x60)[0] != 33868800 or
            struct.unpack_from("<I",vgm,0x18)[0] != 441000):
        raise ValueError("Expected the ten-second YMF278B logo VGM")
    offset = 0x34 + struct.unpack_from("<I",vgm,0x34)[0]
    time = 0
    ram = None
    frames = [[] for _ in range(500)]
    state = {}
    while vgm[offset] != 0x66:
        command = vgm[offset]
        if command == 0x67:
            size, _, start = struct.unpack_from("<3I",vgm,offset+3)
            if vgm[offset+1:offset+3] != b"\x66\x87" or start or ram is not None:
                raise ValueError("Expected one OPL4 SRAM block beginning at $200000")
            ram = vgm[offset+15:offset+7+size]
            offset += 7 + size
        elif command == 0x61:
            time += struct.unpack_from("<H",vgm,offset+1)[0]
            offset += 3
        elif command == 0xd0:
            port, register, value = vgm[offset+1:offset+4]
            offset += 4
            if (port, register, value) in ((1,5,3),(2,2,16),(2,248,0),(2,249,0)):
                continue  # set explicitly during hardware detection and upload
            if port != 2:
                raise ValueError(f"Unexpected OPL4 array {port} in the studio logo")
            # The Xybots player merges redundant writes at 50 Hz. Wave numbers
            # and key/damp writes must always reach the chip, even when repeated.
            trigger = 8 <= register < 32 or 104 <= register < 128
            if trigger or state.get(register) != value:
                frames[round(time/882)].append((register,value))
            state[register] = value
        else:
            raise ValueError(f"Unexpected VGM opcode {command:02x} in the studio logo")
    if time != 441000 or not ram or len(ram) % 256:
        raise ValueError("Incomplete DiHalt Studio audio or sample memory")
    # Channel 23 carries the sampled voices. In the cartridge those writes
    # follow the instruments in the same frame. Up to 63 writes fit one tick.
    score = bytearray()
    pending = []
    for frame in frames:
        frame.sort(key=lambda rv: 8 <= rv[0] <= 0x7f and (rv[0]-8)%24 == 23)
        writes = pending + frame
        score.append(min(len(writes),63))
        for pair in writes[:63]:
            score.extend(pair)
        pending = writes[63:]
    if pending:
        raise ValueError("Studio score extends beyond the logo")
    (out/"studio-score.bin").write_bytes(score)

    place("StudioBitmap", image, alignment=256, descriptors=False)
    place("StudioWaves", ram, descriptors=False)
    (out/"studio-size.inc").write_text(f"StudioBitmapPages equ {len(image)//256}\n"
                                       f"StudioWavePages equ {len(ram)//256}\n")
