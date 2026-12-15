"""Convert saved City Bomber video RAM snapshots into reference sheets and TMX."""
import argparse
import csv
import shutil
import struct
import xml.etree.ElementTree as xml
import zlib
from pathlib import Path

SCENES = {"creditos": 660, "urbano": 5520, "pasarelas": 11880, "bosque": 14880}
SPRITE_SIZES = ((32, 32), (16, 32), (32, 16), (64, 64),
                (8, 8), (16, 8), (8, 16), (16, 16))


def words(data):
    return tuple(value for value, in struct.iter_unpack(">H", data))


def write_png(path, width, height, pixels):
    def chunk(tag, data):
        return (struct.pack(">I", len(data)) + tag + data
                + struct.pack(">I", zlib.crc32(tag + data)))

    lines = b"".join(b"\0" + pixels[start:start + width * 4]
                     for start in range(0, len(pixels), width * 4))
    path.write_bytes(b"\x89PNG\r\n\x1a\n"
                     + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
                     + chunk(b"IDAT", zlib.compress(lines))
                     + chunk(b"IEND", b""))


def palette_rgb(data):
    colors = []
    for value in words(data[1::2]):
        channels = [(value >> shift) & 31 for shift in (0, 5, 10)]
        colors.append(tuple((channel << 3) | (channel >> 2) for channel in channels))
    return colors


def pattern(chars, colors, code, width, height, bank, opaque=False):
    count = width * height // 2
    source = chars[code * count:(code + 1) * count]
    palette = [bytes((*rgb, 255 if ink or opaque else 0))
               for ink, rgb in enumerate(colors[bank * 16:bank * 16 + 16])]
    return b"".join(palette[ink] for packed in source
                    for ink in (packed >> 4, packed & 15))


def atlas(path, entries, cell, columns):
    columns = min(columns, max(1, len(entries)))
    image_width = cell * columns
    image_height = cell * max(1, (len(entries) + columns - 1) // columns)
    image = bytearray(image_width * image_height * 4)
    for index, (width, height, artwork) in enumerate(entries):
        x, y = (index % columns) * cell, (index // columns) * cell
        for row in range(height):
            start = ((y + row) * image_width + x) * 4
            image[start:start + width * 4] = artwork[row * width * 4:(row + 1) * width * 4]
    write_png(path, image_width, image_height, image)
    return image_width, image_height, columns


def sprite_records(data):
    for slot, entry in enumerate(struct.iter_unpack(">8H", data)):
        priority, size, zoom, code, attrs, x, y, _ = entry
        if zoom & 0xff00 or code & 0xff00 == 0xff00:
            code &= 255
        code += (attrs & 0xc0) << 2
        if zoom & 255 == 255 and code == 0:
            continue
        zoom = (zoom & 255) + ((size & 0xc0) << 2)
        if not zoom:
            continue
        width, height = SPRITE_SIZES[(size >> 3) & 7]
        code = code * 128 // (width * height)
        factor = (65536 * 128 // zoom + 0x2ab) / 65536
        scaled_width, scaled_height = round(width * factor), round(height * factor)
        x = (x & 255) - 256 * (attrs & 1)
        y &= 255
        if x >= 256 or x + scaled_width <= 0 or y >= 240 or y + scaled_height <= 16:
            continue
        yield (slot, priority & 255, code, width, height, (attrs >> 1) & 15,
               x, y, int(bool(size & 1)), int(bool(attrs & 32)), zoom,
               scaled_width, scaled_height)


def properties(node, **values):
    container = xml.SubElement(node, "properties")
    for name, value in values.items():
        xml.SubElement(container, "property", name=name, type="int", value=str(value))


def export_scene(dump, destination, name, frame):
    folder = destination / name
    folder.mkdir(parents=True, exist_ok=True)
    chars = (dump / f"{name}-chars.bin").read_bytes()
    tile_words = words((dump / f"{name}-tiles.bin").read_bytes())
    scroll = words((dump / f"{name}-scroll.bin").read_bytes())
    colors = palette_rgb((dump / f"{name}-palette.bin").read_bytes())
    tiles = {}
    layers = []
    for plane, label in ((1, "Fondo"), (0, "Frente")):
        codes = tile_words[plane * 2048:(plane + 1) * 2048]
        attributes = tile_words[(plane + 2) * 2048:(plane + 3) * 2048]
        gids = []
        for code, attr in zip(codes, attributes):
            if not code & 0xf800:
                gids.append(0)
                continue
            opaque = not code & 0x2000 or code & 0xc000 == 0x4000
            pattern_key = (code & 0x7ff, attr & 127, opaque)
            gid = tiles.setdefault(pattern_key, len(tiles) + 1)
            gids.append(gid | (0x80000000 if attr & 128 else 0)
                        | (0x40000000 if code & 0x0800 else 0))
        layers.append((label, gids))

    entries = [(8, 8, pattern(chars, colors, code, 8, 8, bank, opaque))
               for code, bank, opaque in tiles]
    width, height, columns = atlas(folder / "tiles.png", entries, 8, 32)
    document = xml.Element("map", version="1.10", orientation="orthogonal", renderorder="right-down",
                           width="64", height="32", tilewidth="8", tileheight="8",
                           infinite="0", nextlayerid="4", nextobjectid="257")
    properties(document, fotograma_mame=frame, rotacion_arcade=270)
    tileset = xml.SubElement(document, "tileset", firstgid="1", name="Patrones VRAM",
                             tilewidth="8", tileheight="8", tilecount=str(len(tiles)),
                             columns=str(columns))
    xml.SubElement(tileset, "image", source="tiles.png", width=str(width), height=str(height))
    for (code, bank, opaque), gid in tiles.items():
        properties(xml.SubElement(tileset, "tile", id=str(gid - 1)),
                   patron=code, banco=bank, opaco=int(opaque))
    for layer_id, (label, gids) in enumerate(layers, 1):
        layer = xml.SubElement(document, "layer", id=str(layer_id), name=label, width="64", height="32")
        base_x = (2 - layer_id) * 512
        base_y = (0xf00 + (layer_id - 1) * 128) // 2
        x = (scroll[base_x + 112] & 255) | ((scroll[base_x + 368] & 1) << 8)
        properties(layer, scroll_x_hardware=x, scroll_y_hardware=scroll[base_y + 24])
        data = xml.SubElement(layer, "data", encoding="csv")
        data.text = "\n" + ",\n".join(",".join(map(str, gids[i:i + 64]))
                                      for i in range(0, len(gids), 64)) + "\n"

    objects = xml.SubElement(document, "objectgroup", id="3", name="Sprites visibles", visible="0")
    sprite_atlas = {}
    with (folder / "sprites.csv").open("w", encoding="utf-8", newline="") as file:
        writer = csv.writer(file)
        writer.writerow(("slot", "prioridad", "patron", "ancho_nativo", "alto_nativo", "banco",
                         "x_hardware", "y_hardware", "flip_x", "flip_y", "zoom",
                         "ancho_dibujado", "alto_dibujado", "celda_png"))
        for entry in sprite_records((dump / f"{name}-sprites.bin").read_bytes()):
            slot, priority, code, w, h, bank, x, y, flip_x, flip_y, zoom, sw, sh = entry
            index = sprite_atlas.setdefault((code, w, h, bank), len(sprite_atlas))
            writer.writerow((*entry, index))
            node = xml.SubElement(objects, "object", id=str(slot + 1), name=f"Sprite {slot}",
                                  x=str(x), y=str(y), width=str(sw), height=str(sh))
            properties(node, celda_png=index, zoom=zoom, prioridad=priority)
    entries = [(w, h, pattern(chars, colors, code, w, h, bank))
               for code, w, h, bank in sprite_atlas]
    atlas(folder / "sprites.png", entries, 64, 8)
    xml.indent(document)
    xml.ElementTree(document).write(folder / "mapa.tmx", encoding="utf-8", xml_declaration=True)
    shutil.copyfile(dump / f"{name}.png", folder / "pantalla.png")
    print(name, f"{len(tiles)} tiles,", f"{len(sprite_atlas)} patrones de sprite")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capturas", type=Path)
    parser.add_argument("salida", type=Path)
    options = parser.parse_args()
    for scene, frame in SCENES.items():
        export_scene(options.capturas, options.salida, scene, frame)
