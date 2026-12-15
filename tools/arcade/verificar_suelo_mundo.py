"""Compare the packed port resources with the 68000 material return value during replay."""
import argparse
import csv
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "v9990/arcade"))
from world_ground import material_rows


def compare(directory):
    maps = [material_rows(ROOT / "v9990/recursos", s) for s in range(1,6)]
    total, errors, axes, splits = ([0]*5 for _ in range(4))
    with (directory / "material.csv").open() as source:
        for record in csv.reader(source):
            frame, stage, x, y, expected = map(int, record)
            if stage == 3:
                x %= 256
            rows, cells = maps[stage-1]
            if y//8 >= len(rows) or x//8 >= len(rows[0]):
                continue
            actual = cells[rows[y//8][x//8]][8*(y%8)+x%8]
            total[stage-1] += 1
            if actual != expected:
                if errors[stage-1] < 5:
                    print(f"Frame {frame}, stage {stage}, X={x}, Y={y}: 68000={expected}, MSX={actual}")
                errors[stage-1] += 1
    with (directory / "ejes.csv").open() as source:
        for record in csv.reader(source):
            _, stage, yf, dyf, yb, dyb, xb, dxb, xf, dxf = map(int, record)
            axes[stage-1] += 1
            splits[stage-1] += bool(dyf or dyb or dxb or dxf or yf != yb or xf != xb)
    for i in range(5):
        print(f"Stage {i+1}: {total[i]-errors[i]}/{total[i]} materials; "
              f"{axes[i]-splits[i]}/{axes[i]} scroll samples uniform across both planes")
    return all(total) and all(axes) and not any(errors) and not any(splits)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace", type=Path)
    if not compare(parser.parse_args().trace):
        raise SystemExit(1)
