"""Build P1 ground response maps and pixel-accurate flank masks from $DFAA."""
import struct
import sys
from pathlib import Path

from pista import program_roms

def faces(raw, height, program):
    # $DFF2 requires the primary shape. $E012 requires the secondary
    # shape, and $E02C exempts inactive faces. Bits increase with chassis X.
    entries = struct.iter_unpack(">4H", raw)
    masks = {bytes(8): 0}
    unique = {}
    rows = []
    for _ in range(height):
        row = bytearray()
        for column in range(32):
            front, _, _, _ = next(entries)
            if not front & 0x78:
                continue
            base = (front >> 4) & 0x1f8
            mask = bytes(program[0xe36c+base+y] & program[0xe56c+base+y] for y in range(8))
            if any(mask):
                row.extend((column, masks.setdefault(mask, len(masks))))
        key = bytes(row) + b"\xff"
        unique.setdefault(key, 0)
        rows.append(key)
    if len(masks) > 32:
        raise ValueError("Face shapes exceed the 256-byte dictionary")
    header = b"".join(masks).ljust(256, b"\0")
    base = 0x8000 + len(header) + 2*height
    for row in unique:
        unique[row] = base
        base += len(row)
    if base > 0xc000:
        raise ValueError("Face lookup exceeds the ASCII16 bank")
    return header + b"".join(struct.pack("<H", unique[r]) for r in rows) + b"".join(unique)

def convert(capture, output, stage, program):
    raw = (capture / f"terrain{stage}.raw").read_bytes()
    words = (capture / f"masks{stage}.raw").read_bytes()
    if not raw or len(raw) % 32 or len(words) != 8 * len(raw):
        raise ValueError(f"Invalid stage {stage} collision capture")
    height = len(raw) // 32
    ground = bytes((lo & 15) | ((hi & 15) << 4) for lo, hi in zip(raw[::2], raw[1::2]))
    (output / f"suelo{stage}.bin").write_bytes(ground)
    (output / f"cara{stage}.bin").write_bytes(faces(words, height, program))


if __name__ == "__main__":
    capture, output = map(Path, sys.argv[1:3])
    low, _ = program_roms(Path(__file__).resolve().parents[2] / "original/citybomb.zip")
    for stage in (1, 2):
        convert(capture, output, stage, low)
