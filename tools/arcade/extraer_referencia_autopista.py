"""Extract and cross-check a straight highway pass from medir_zoom_autopista.lua."""
import csv
import sys
from pathlib import Path


def extract(directory, destination):
    with (directory / "zoom-sat.csv").open() as source:
        published = {int(r["frame"]): r for r in csv.DictReader(source)
                     if r["actor"] == "82700" and r["type"] == "16"}
    fields = ("frame", "logicYQ8", "drawYQ8", "tyreYQ8", "tyreXQ8", "before", "target",
              "zoom", "outputYQ8", "outputXQ8", "renderCamYQ8", "renderCamXQ8", "satX", "satY")
    rows = []
    previous_draw_y = None
    with (directory / "zoom-tabla.csv").open() as source:
        for record in csv.DictReader(source):
            if record["actor"] != "82700" or record["type"] != "16" or record["pc"] != "161ea":
                continue
            frame = int(record["frame"])
            if not 14482 <= frame < 14558:
                continue
            render = published[frame+1]
            logic, draw, tyre, old, target = (
                int(record[k]) for k in ("logicYQ8", "drawYQ8", "tyreYQ8", "before", "target"))
            new = int(render["zoom"])
            offset = 4096-16*(32768//new)
            dy, dx, cy, cx, sat_x, sat_y = (
                int(render[k]) for k in ("drawYQ8", "drawXQ8", "renderCamYQ8", "renderCamXQ8", "satX", "satY"))
            # $D6F8 runs before integration. $3298 subtracts the fractional
            # camera before shifting to pixels, then the SAT encodes signed X.
            origin, draw_x, tyre_x = (int(record[k]) for k in ("logicXQ8", "drawXQ8", "tyreXQ8"))
            checks = (
                (int(record["pose"]), int(record["speedQ8"]), int(record["material"])) == (0, 1280, 12),
                tyre == draw+2048 and tyre_x == draw_x+768,
                new == old+8*((target > old)-(target < old)),
                int(render["logicYQ8"]) == logic+1280 and int(render["logicXQ8"]) == origin,
                dy == logic+offset and dx == origin+offset,
                (dy-cy-4096)//256 % 512 == sat_x % 512 and (dx-cx-4096)//256 == sat_y,
                previous_draw_y is None or draw == previous_draw_y,
            )
            if not all(checks):
                raise ValueError(f"Arcade data diverged at frame {frame}: {checks}")
            rows.append((frame, logic, draw, tyre, tyre_x, old, target, new, dy, dx, cy, cx, sat_x, sat_y))
            previous_draw_y = dy
    if len(rows) != 75:
        raise ValueError(f"Expected 75 updates from the full INP, got {len(rows)}")
    with destination.open("w", newline="") as output:
        writer = csv.writer(output, lineterminator="\n")
        writer.writerow(fields)
        writer.writerows(rows)


if __name__ == "__main__":
    extract(Path(sys.argv[1]), Path(sys.argv[2]))
