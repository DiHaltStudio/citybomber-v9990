"""Convert the darker pursuit car and its World-set spawn instructions."""
import struct
import sys
from pathlib import Path

from exportar import palette_rgb


def convert(snapshot, low, palette, output):
    capture = snapshot.read_bytes()
    rgb = palette_rgb(capture[69632:])
    destination = list(struct.iter_unpack("3B", palette.read_bytes()[48:96]))

    def convert_poses(bank, poses):
        ink = [0]
        for color in rgb[bank * 16 + 1:(bank + 1) * 16]:
            ink.append(min(range(1, 16), key=lambda n: sum(
                (source // 8 - dest) ** 2 for source, dest in zip(color, destination[n]))))
        sheet = bytearray()
        for code, mirror in poses:
            native = capture[code * 512:(code + 1) * 512]
            pixels = [ink[n] for b in native for n in (b >> 4, b & 15)]
            for top, left in ((0, 0), (0, 16), (16, 0), (16, 16)):
                for yy in range(top, top + 16):
                    row = [pixels[(31 - xx if mirror else xx) * 32 + 31 - yy]
                           for xx in range(left, left + 16)]
                    sheet.extend(a * 16 + b for a, b in zip(row[::2], row[1::2]))
        return sheet

    sheet = convert_poses(5, ((64, False), (65, False), (65, True), (66, False), (66, True)))
    (output / "actor07-tiles.bin").write_bytes(sheet + bytes(128))
    # Frame 17616, SAT 152, code 111, 32x32, bank 10. The native object is 17h.
    (output / "actor07-trampa.bin").write_bytes(convert_poses(10, ((111, False),)))
    # The subtype-0 shell shares native graphic 502 with the player's
    # bazooka but uses native palette 3 (slot 153 at frame 20632).
    shell = capture[502 * 128:503 * 128]
    source = [n for value in shell for n in (value >> 4, value & 15)]
    shell_inks = [0] + [min(range(1, 16), key=lambda n: sum(
        (a // 8 - b) ** 2 for a, b in zip(color, destination[n])))
        for color in rgb[49:64]]
    output_shell = bytearray()
    for size in (16, 24, 32):
        for top in range(0, size, 16):
            for left in range(0, size, 16):
                for row in range(top, top + 16):
                    pixels = [shell_inks[source[(x * 16 // size) * 16 + 15 - row * 16 // size]]
                              if row < size and x < size else 0 for x in range(left, left + 16)]
                    output_shell.extend(a * 16 + b for a, b in zip(pixels[::2], pixels[1::2]))
    (output / "actor07-obus.bin").write_bytes(output_shell)
    # $E7C2 has a forward and a rear stream. Dispatch 8 also calls $EC36,
    # then changes the initial zoom from $80 to $3F.
    rom = low.read_bytes()
    for stage in (1,3):
        spawns=[]
        for side, ptr in enumerate(struct.unpack_from(">2I",rom,0xee0e+8*stage)):
            while True:
                y,x,command,driver,_ = struct.unpack_from(">HHBBH",rom,ptr)
                if y==0xffff: break
                if command in (6,8):
                    trigger = max(0, y+(64 if side else -336))
                    spawns.append((trigger,y,(x+8)&0xfff0,driver,command))
                ptr+=8
        data = b"".join(struct.pack("<3H2B",*r) for r in sorted(spawns,key=lambda r:r[0]))
        (output / f"actor07-fase{stage+1}.bin").write_bytes(data+b"\xff\xff")


if __name__ == "__main__":
    convert(*(Path(arg) for arg in sys.argv[1:]))
