"""Build the START–GATE overlay from the six original progress-gauge sprites."""
import csv
import struct
import subprocess
import sys
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from arcade_art import pattern_sheet

# $1B47A, $1B422: repeated line segments, final segment and position of GATE.
# The ranch stretches its first six segments to 26×13 and offsets them to X=7.
COURSES = ((9, 145, 161), (8, 130, 146), (3, 53, 69), (10, 173, 189), (6, 157, 173))
MAX_STEPS = (151, 137, 59, 180, 183)
TILE_ZERO = 352                 # The result-panel font ends at tile 351 of plane B.
SHIELD_ZERO = 672                # 40 gray patterns, then 40 red (see panel.asm).


def shield_digits(resources, palette):
    # $97A8 draws the same doubled 8px digits as the result panel. Inks
    # 9,10,11,14 of native palettes 10 and 15, measured in the running World set.
    glyphs = zlib.decompress((resources / "marcadores.zlib").read_bytes())[24:]
    native_colors = (((23,23,25), (23,23,24), (20,20,20), (9,9,11)),
                     ((30,14,14), (29,8,8), (21,0,0), (11,0,0)))
    for colors in native_colors:
        inks = {0:0}
        for i, rgb in enumerate(colors, 3):
            inks[i] = min(range(1,16), key=lambda n:sum((a-b)**2 for a,b in zip(rgb,palette[n])))
        for tile in range(195-96, 235-96):
            start = tile//32*1024 + tile%32*4
            yield bytes(inks[(glyphs[start+y*128+x//2] >> (0 if x&1 else 4)) & 15]
                        for y in range(8) for x in range(8))


def load_shapes(folder, palette):
    # The source atlas contains the native, unrotated RGBA sprites, no scenery.
    atlas = subprocess.check_output(["ffmpeg", "-v", "error", "-i", str(folder / "sprites.png"),
                                     "-pix_fmt", "rgba", "-f", "rawvideo", "-"])
    shapes = {}
    with (folder / "sprites.csv").open() as f:
        for r in csv.DictReader(f):
            code = int(r["patron"])
            if code in shapes or code not in (465, 51, 104, 928, 54, 110):
                continue
            cell = int(r["celda_png"])
            w, h = int(r["ancho_nativo"]), int(r["alto_nativo"])
            x0, y0 = 64*(cell % 8), 64*(cell // 8)
            rows = []
            for y in range(w):
                row = []
                for x in range(h):
                    offset = 4*((y0+x)*512+x0+w-1-y)
                    red, green, blue, alpha = atlas[offset:offset+4]
                    rgb = (red>>3, green>>3, blue>>3)
                    ink = min(range(1,16), key=lambda i:sum((a-b)**2 for a,b in zip(rgb,palette[i])))
                    row.append(ink if alpha else 0)
                rows.append(row)
            shapes[code] = rows
    return shapes


def pack_progress(place, out):
    colors = (out / "rival_colors.bin").read_bytes()[48:]
    palette = list(struct.iter_unpack("3B", colors))
    shapes = load_shapes(Path(__file__).resolve().parents[2] / "original/referencia/urbano", palette)
    tiles = {bytes(64):0}
    for stage, ((segments, last, gate), limit) in enumerate(zip(COURSES, MAX_STEPS)):
        width, height = 24, 200
        canvas = bytearray(width*height)

        def draw(code, arcade_x, arcade_y, zoom=128):
            src = shapes[code]
            h0, w0 = len(src), len(src[0])
            w, h = round(w0*128/zoom), round(h0*128/zoom)
            # P1's 64×64 upper-left priority region puts the road over plane B.
            # Shorten the ruler to 2/3 height and keep the labels and car intact.
            if code == 928:
                h = (2*h+2)//3
            left, top = arcade_y-24, 200-(2*arcade_x)//3-h
            for dy in range(h):
                for dx in range(w):
                    x, y = left+dx, top+dy
                    ink = src[dy*h0//h][dx*w0//w]
                    if ink and 0 <= x < width and 0 <= y < height:
                        canvas[y*width+x] = ink

        def names(first, rows):
            data = bytearray()
            for row in range(first, first+rows):
                for col in range(3):
                    start = row*8*width+col*8
                    tile = b"".join(canvas[start+i*width:start+i*width+8] for i in range(8))
                    idx = tiles.setdefault(tile,len(tiles))
                    data.extend(struct.pack("<H", TILE_ZERO+idx if idx else 0))
            return data

        draw(51,8,24)
        draw(104,8,40)
        for n in range(segments):
            if stage==4: draw(928,16+25*n,23,80)
            else: draw(928,16+16*n,28)
        draw(928,last,28)
        draw(54,gate,24)
        draw(110,gate,40)
        base = canvas.copy()
        data = names(0,25)
        data.extend(bytes(512-len(data)))  # includes a 150-byte transparent map for erasing
        for step in range(limit+1):
            canvas[:] = base
            draw(465,step,28)
            first = min(22,(184-(2*step)//3)//8)
            patch = bytes((first,)) + names(first,3)
            data.extend(patch + bytes(32-len(patch)))
        place(f"Progress{stage+1}", data, True, descriptors=False)
    if TILE_ZERO + len(tiles) > SHIELD_ZERO:
        raise ValueError("Progress tiles overlap the shield countdown")
    resources = Path(__file__).resolve().parents[1] / "recursos"
    patterns = list(tiles) + [bytes(64)]*(SHIELD_ZERO-TILE_ZERO-len(tiles))
    patterns.extend(shield_digits(resources, palette))
    sheet = pattern_sheet(patterns)
    if TILE_ZERO*32 + len(sheet) > 0x6000:
        raise ValueError("Progress tiles overlap the extra launch glyphs")
    place("ProgressTiles", sheet)
