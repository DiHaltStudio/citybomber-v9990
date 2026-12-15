"""Extract the grass overlays from the dumps made by capturar_armamento.lua."""
import argparse
import zlib
from pathlib import Path

from exportar import sprite_records


def extract(dumps):
    observed = set()
    for frame in (9978, 10008):
        sprites = (dumps / f"{frame}-sprites.bin").read_bytes()
        observed.update(code for _, _, code, w, h, bank, *_ in sprite_records(sprites)
                        if bank == 12 and w == h == 32 and 94 <= code <= 97)
    if observed != {94, 95, 96, 97}:
        raise ValueError("Expected the four grass patterns from the recorded rural stage")
    chars = (dumps / "10008-chars.bin").read_bytes()
    # Palette words use the low byte of each of the two native bus words.
    palette = (dumps / "10008-palette.bin").read_bytes()[1::2]
    return zlib.compress(chars[94*512:98*512] + palette[12*32:13*32], 9)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dumps", type=Path)
    parser.add_argument("asset", type=Path)
    args = parser.parse_args()
    args.asset.write_bytes(extract(args.dumps))
