"""Extract the equipment and weapon character patterns used by the World set."""
import argparse
import json
import struct
import zlib
from pathlib import Path

from exportar import palette_rgb, pattern, sprite_records


def expand(dumps):
    # The 16x16 object table at $1648e selects 509, 508, 510 or 511.
    # Shell explosion and fragment descriptors come from $91c4 and $906a.
    specifications = [
        ("DropSpeed", 3700, 509, 16, 0),
        ("DropJump", 3700, 508, 16, 0),
        ("DropShield", 3909, 510, 16, 2),
        ("DropCannon", 3909, 511, 16, 2),
        ("Mount", 3909, 497, 16, 2),
        ("MountTurn", 3910, 499, 16, 2),
        ("Shell", 3910, 502, 16, 2),
        ("Blast0", 3962, 112, 32, 0),
        ("Blast1", 3971, 113, 32, 0),
        ("Blast2", 3982, 114, 32, 0),
        ("Fragment", 9836, 469, 16, 0),
        ("Shield", 10008, 472, 16, 2),
        ("ShieldFlash", 10008, 472, 16, 3),
    ]
    # Ensure the recorded controls, sprite slots and frame numbering match.
    for frame,slot,code in ((3700,152,508),(3909,132,497),(3910,133,502),
                            (3962,133,112),(3971,133,113),(3982,133,114),
                            (9836,137,469),(10008,141,472)):
        sat = dict((r[0],r) for r in sprite_records((dumps/f"{frame}-sprites.bin").read_bytes()))
        assert sat[slot][2] == code, (frame,slot,sat[slot])
    result = {}
    for name,frame,code,size,bank in specifications:
        chars = (dumps/f"{frame}-chars.bin").read_bytes()
        palette = palette_rgb((dumps/f"{frame}-palette.bin").read_bytes())
        src = pattern(chars,palette,code,size,size,bank)
        colors = []
        for y in range(size):
            for x in range(size):
                i = 4 * (x*size + size-1-y)
                r,g,b,a = src[i:i+4]
                colors.append((r>>3)|((g>>3)<<5)|((b>>3)<<10) if a else 65535)
        result[name] = dict(frame=frame, code=code, bank=bank, size=size,
                            pixels=struct.pack(f">{len(colors)}H",*colors).hex())
    return zlib.compress(json.dumps(result, separators=(",",":")).encode(), 9)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dumps",type=Path)
    parser.add_argument("output",type=Path)
    args = parser.parse_args()
    args.output.write_bytes(expand(args.dumps))
