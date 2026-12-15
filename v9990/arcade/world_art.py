"""Reconstruct the native five-stage road and optionally export it for Tiled."""
import argparse
import base64
import struct
import sys
import zlib
from pathlib import Path
from xml.etree import ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "original/herramientas"))
sys.path.insert(0, str(ROOT / "v9990"))

REFERENCE = ROOT / "original/referencia/mundo"
RESOURCES = ROOT / "v9990/recursos"
NAMES = ("clasificacion", "carrera", "fase3", "fase4", "fase5")
HEIGHTS = (4096, 3712, 1632, 4864, 4928)
ROW_SIZE = 5 + 32*136
SIDE_CELL = struct.Struct(">HB4H")
HEADER = struct.Struct("<4sHHH")
TILE = struct.Struct("<64H")


def load_world(stage, resources=RESOURCES):
    """Return (RGB555 tiles, rows of IDs) in native world X and increasing Y.

    Tile 0 is black. Index road X by x//8 directly in 96-wide worlds and
    by (x//8)%32 in the tunnel. Rows start at world Y=0, below the car.
    """
    if not 1 <= stage <= 5:
        raise ValueError(f"Unknown arcade stage {stage}")
    source = zlib.decompress((resources / f"mundo{stage}.zlib").read_bytes())
    magic, width, height, count = HEADER.unpack_from(source)
    row = struct.Struct(f"<{width}H")
    start = HEADER.size
    end = start + count*TILE.size
    if (magic != b"CBW1" or width != (32 if stage == 3 else 96)
            or height != HEIGHTS[stage-1] or len(source) != end+height*row.size):
        raise ValueError(f"Invalid native world {stage}")
    return list(TILE.iter_unpack(source[start:end])), list(row.iter_unpack(source[end:]))


def read_windows(stage, capture):
    # The first road uses the first recording. Its camera differs from the
    # five-stage replay even though its static map and character RAM agree.
    if capture and stage != 1:
        left = (capture / f"origen{stage}.raw").read_bytes()
        sides = (capture / f"laterales{stage}.raw").read_bytes()
        return struct.pack(">H", len(left)) + left + sides
    return zlib.decompress((REFERENCE / f"ventana-{NAMES[stage-1]}.zlib").read_bytes())


def world_tiles(stage, capture, *, compose=None):
    from arcade_art import arcade_cell
    compose = compose or arcade_cell
    from pista import Course, program_roms, urban_buildings
    raw = zlib.decompress((RESOURCES / (NAMES[stage-1]+".zlib")).read_bytes())
    height = HEIGHTS[stage-1]
    if len(raw) != height*ROW_SIZE:
        raise ValueError(f"Route capture does not cover stage {stage}")
    ids = {(0,)*64: 0}
    names = []
    if stage != 3:
        low, high = program_roms(ROOT / "original/citybomb.zip")
        course = Course(low, high, stage)
        buildings = urban_buildings(low, high) if stage == 1 else {}
        window = read_windows(stage, capture)
        captured_rows, = struct.unpack_from(">H", window)
        if captured_rows != height:
            raise ValueError(f"Window and original map differ for stage {stage}")
        origins = window[2:2+height]
        extra = {(y,x): (back,ba,front,fa)
                 for y,x,back,ba,front,fa in SIDE_CELL.iter_unpack(window[2+height:])}
        snapshots = sorted(capture.glob(f"stage{stage}-00000-*.bin"))
        if not snapshots:
            raise ValueError(f"Missing stage{stage}-00000 character/palette snapshot in {capture}")
        initial = snapshots[0].read_bytes()
        if len(initial) != 65536 + 4096 + 8192:
            raise ValueError(f"Invalid character/palette snapshot {snapshots[0]}")
        patterns = [initial[i:i+32] for i in range(0,65536,32)]
        cram = initial[65536+4096+1::2]
        palettes = [cram[i:i+32] for i in range(0,len(cram),32)]

    def plane(word, attr):
        return struct.pack(">HH",word,attr) + patterns[word & 2047] + palettes[attr & 127]

    def building_front(graphic):
        attr = 16 + (graphic >> 12) + ((graphic & 0x0400) >> 3)
        return 0xe080 + (graphic & 0x0bff), attr

    for y in range(height):
        offset = y*ROW_SIZE
        frame, index, _ = struct.unpack_from(">HHB",raw,offset)
        if index != y:
            raise ValueError(f"Missing row {y} at MAME frame {frame}")
        ring = [raw[p:p+136] for p in range(offset+5,offset+ROW_SIZE,136)]
        if stage == 3:
            # $C434 locks the generator X to zero, $CB3C draws the back
            # plane. Turning pans over this same physical 32-character ring.
            names.append([ids.setdefault(compose(r),len(ids)) for r in ring])
            continue
        for record in ring:
            for pos in (0,68):
                word,attr = struct.unpack_from(">HH",record,pos)
                patterns[word & 2047] = record[pos+4:pos+36]
                palettes[attr & 127] = record[pos+36:pos+68]
        sec = course.section(y*8)
        start = sec[2]//8
        stop = start + sec[3]*4
        row = [0]*96
        for x in range(start,stop):
            if origins[y] <= x < origins[y]+32:
                record = ring[x%32]
                column = x-origins[y]
                # The board can leave the outer strips unstamped beyond
                # its visible 224px. P1 also shows the two tiles on each side.
                if column < 2 or column >= 30:
                    _, graphic = buildings.get((y,x), (0,0))
                    if graphic & 0x0bff and record[68:70] == b"\xe0\x80":
                        record = record[:68] + plane(*building_front(graphic))
            elif (y,x) in extra:
                back,ba,front,fa = extra[y,x]
                record = plane(back,ba) + plane(front,fa)
            else:
                _,back,ba = course.cell(x*8,y*8,False)
                _,front,fa = course.cell(x*8,y*8,True)
                if (y,x) in buildings:
                    _, graphic = buildings[y,x]
                    if graphic:
                        front,fa = building_front(graphic)
                    else:
                        front = 0xe080
                record = plane(back,ba) + plane(front,fa)
            row[x] = ids.setdefault(compose(record),len(ids))
        names.append(row)
    return list(ids),names


def save_world(stage, tiles, rows, output):
    width, height = len(rows[0]), len(rows)
    row = struct.Struct(f"<{width}H")
    source = (HEADER.pack(b"CBW1",width,height,len(tiles))
              + b"".join(TILE.pack(*tile) for tile in tiles)
              + b"".join(row.pack(*names) for names in rows))
    (output / f"mundo{stage}.zlib").write_bytes(zlib.compress(source,9))
    print(f"Etapa {stage}: {width} x {height}, {len(tiles)} patrones RGB555", flush=True)


def write_map(output, name, tiles, rows):
    from arcade_art import RGB
    from exportar import atlas
    width = len(rows[0])
    image = name + "-tiles.png"
    rgba = [bytes((*rgb,255)) for rgb in RGB]
    entries = [(8,8,b"".join(rgba[ink] for ink in tile)) for tile in tiles]
    w,h,cols = atlas(output / image,entries,8,32)
    height = len(rows)
    root = ET.Element("map",version="1.10",orientation="orthogonal",backgroundcolor="#000000",
                      renderorder="right-down",width=str(width),height=str(height),
                      tilewidth="8",tileheight="8",infinite="0",nextlayerid="2")
    ts = ET.SubElement(root,"tileset",firstgid="1",name=name,tilewidth="8",tileheight="8",
                       tilecount=str(len(tiles)),columns=str(cols))
    ET.SubElement(ts,"image",source=image,width=str(w),height=str(h))
    layer = ET.SubElement(root,"layer",id="1",name="Circuito",width=str(width),height=str(height))
    data = ET.SubElement(layer,"data",encoding="base64",compression="zlib")
    # Tiled Y grows down, while the original advances up the monitor.
    raw = b"".join(struct.pack(f"<{width}I",*row) for row in reversed(rows))
    data.text = base64.b64encode(zlib.compress(raw,9)).decode("ascii")
    ET.indent(root)
    ET.ElementTree(root).write(output / (name+".tmx"),encoding="utf-8",xml_declaration=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--captura",type=Path,help="Rebuild from capturar_fases.lua dumps")
    parser.add_argument("--recursos",type=Path,default=RESOURCES)
    parser.add_argument("--salida",type=Path,default=REFERENCE)
    parser.add_argument("--solo-recursos",action="store_true")
    args = parser.parse_args()
    args.salida.mkdir(parents=True,exist_ok=True)
    if args.captura:
        args.recursos.mkdir(parents=True,exist_ok=True)
    for stage,name in enumerate(NAMES,1):
        if args.captura:
            tiles,rows = world_tiles(stage,args.captura)
            save_world(stage,tiles,rows,args.recursos)
            if stage != 3:
                windows = read_windows(stage,args.captura)
                (args.salida / f"ventana-{name}.zlib").write_bytes(zlib.compress(windows,9))
        else:
            tiles,rows = load_world(stage,args.recursos)
        if not args.solo_recursos:
            write_map(args.salida,name,tiles[1:],rows)
