"""Place the airport patterns and page-flipped map updates in ASCII16 ROM."""
import struct
import zlib

from arcade_art import pattern_sheet


def pack_ending(place, resources, output):
    for name, filename in (("Ending","final.zlib"),("Opening","apertura.zlib")):
        raw = zlib.decompress((resources / filename).read_bytes())
        size, = struct.unpack_from("<I", raw)
        if not 0 < size <= 0x20000 or size % 1024 or raw[-1] != 253:
            raise ValueError(f"Invalid cinematic data in {filename}")
        place(name + "Tiles", raw[4:4+size])
        place(name + "Stream", raw[4+size:], True)
    panel = (output / "panel.bin").read_bytes()
    glyphs = zlib.decompress((resources / "marcadores.zlib").read_bytes())
    if len(panel) != 2048 or len(glyphs) != 24 + 8192:
        raise ValueError("Unexpected result panel code or font size")
    # The 8px digits start at P1 tile 239. The panel sheet begins at tile 96.
    # Sample those indexed glyphs to preserve their inks and transparent border.
    extra = []
    for side, size in ((2, 12), (3, 18)):
        for glyph in range(11):
            n = 239 - 96 + glyph
            origin = 24 + n//32*1024 + n%32*4
            for ty in range(side):
                for tx in range(side):
                    tile = bytearray(64)
                    for y in range(8):
                        for x in range(8):
                            px, py = tx*8+x, ty*8+y
                            if px < size and py < size:
                                sx, sy = px*8//size, py*8//size
                                pair = glyphs[origin + sy*128 + sx//2]
                                tile[y*8+x] = (pair >> (0 if sx&1 else 4)) & 15
                    extra.append(tile)
    # Ten 8px blue result digits at P1 tile 911. The 16px originals already
    # contain each pixel twice on both axes.
    for digit in range(10):
        tile = bytearray()
        for y in range(8):
            for x in range(8):
                n = 250-96 + digit*4 + (y//4)*2 + x//4
                origin = 24 + n//32*1024 + n%32*4
                tile.append(glyphs[origin + (y%4)*256 + x%4] >> 4)
        extra.append(tile)
    atlas = pattern_sheet(extra)
    title_colors = (output / "title-colors.bin").read_bytes()
    data = panel + glyphs + atlas + title_colors
    if len(atlas) != 5120 or len(title_colors) != 16*36 or len(data) > 16384:
        raise ValueError("Invalid launch glyphs or title colors in the panel's ASCII16 bank")
    place("PanelCode", data, True)
