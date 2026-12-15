"""Compile the capture driver's input timeline into MAME 0.286's INP format.

The CSV contains player input port values, not ROM data or emulator state.
The transient INP stays under build/. Each frame is a 12-byte attotime,
a 4-byte playback speed, and the City Bomber driver's 82-byte input record.
MAME's speed estimate is informational: a fixed 1.0 does not change inputs.
"""
import argparse
import csv
import struct
import zlib
from pathlib import Path

FRAME_ATTOSECONDS = 16_499_999_999_932_416


def compile_input(source, destination):
    changes = {}
    previous_frame = -1
    with source.open() as handle:
        for row in csv.DictReader(handle):
            frame, offset, value = (int(row[key]) for key in ("frame", "offset", "value"))
            if frame < 0 or frame < previous_frame:
                raise ValueError("Input frames must be nonnegative and ordered")
            previous_frame = frame
            if offset == -1:
                if frame == 0:
                    raise ValueError("Input timeline must contain at least one frame")
                count = frame
                break
            if not 0 <= offset <= 80 or offset % 4:
                raise ValueError(f"Invalid input offset: {offset}")
            if not 0 <= value < 1 << (16 if offset == 80 else 32):
                raise ValueError(f"Input value out of range at frame {frame}")
            changes.setdefault(frame, []).append((offset, value))
        else:
            raise ValueError("Missing end-of-input row")
    header = bytearray(64)
    header[:8] = b"MAMEINP\0"
    header[16:18] = bytes((3, 0))
    header[20:28] = b"citybomb"
    version = b"MAME 0.286 (unknown)"
    header[32:32+len(version)] = version
    body = bytearray(82)
    raw = bytearray()
    for frame in range(count):
        for offset, value in changes.get(frame, ()):
            size = 2 if offset == 80 else 4
            body[offset:offset+size] = value.to_bytes(size, "little")
        seconds, fraction = divmod(frame * FRAME_ATTOSECONDS, 10**18)
        raw.extend(struct.pack("<IQI", seconds, fraction, 0x100000))
        raw.extend(body)
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_bytes(header + zlib.compress(raw, 9))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    compile_input(args.source, args.destination)
