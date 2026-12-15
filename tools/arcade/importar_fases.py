"""Import complete MAME road strips and the 68000 collision maps for the P1 port."""
import argparse
import struct
import sys
import zlib
from pathlib import Path

from convertir_terreno import convert
from pista import program_roms

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "v9990/arcade"))
from cattle import extract_cattle
from helicopter import extract_helicopter
from roadside import extract_trees
from trucks import extract_trucks
from police import extract_police

NAMES = ("clasificacion", "carrera", "fase3", "fase4", "fase5")


def import_stage(capture, output, stage, low):
    gate, = struct.unpack_from(">H", low, 0x3a60 + (stage - 1)*2)
    data = (capture / f"ruta{stage}.raw").read_bytes()
    rows = gate // 8 + 32
    if len(data) != rows * (32*136 + 5):
        raise ValueError(f"Stage {stage} requires {rows} rows, got {len(data)/(32*136+5):.2f}")
    for row in range(rows):
        if struct.unpack_from(">H", data, row*(32*136+5)+2)[0] != row:
            raise ValueError(f"Missing row {row} in stage {stage}")
    convert(capture, output, stage, low)
    if stage == 1:
        extract_trucks(low, capture, output)
    if stage == 2:
        extract_trees(low, capture, output)
    if stage == 3:
        extract_helicopter(capture, output)
        extract_police(capture, output)
    if stage == 5:
        extract_cattle(capture, low, output)
    (output / f"{NAMES[stage-1]}.zlib").write_bytes(zlib.compress(data, 9))
    print(f"{stage}: {rows} rows, gate {gate} px")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("stages", type=int, nargs="+", choices=range(1, 6))
    args = parser.parse_args()
    low, _ = program_roms(ROOT / "original/citybomb.zip")
    for stage in args.stages:
        import_stage(args.capture, args.output, stage, low)
