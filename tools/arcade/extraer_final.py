"""Convert the automatic ending captured by capturar_final.lua to P1 tile updates."""
import array
from collections import Counter
from pathlib import Path
import struct
import subprocess
import sys
import zlib

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "v9990"))
from arcade_art import distance, pattern_sheet, quantize

# The automatic arrival ends with the flashing CONGRATULATION. The race HUD,
# player's past score and the recorded results do not belong to the animation.
FRAMES = 390
WIDTH, HEIGHT = 224, 200
BANK, BASE_TILE = 16384, 2048


def convert(source, destination, frames=FRAMES, cuts=None, blank_tail=0):
    rgb = subprocess.check_output([
        "ffmpeg", "-v", "error", "-f", "rawvideo", "-pix_fmt", "bgra", "-s", "256x224",
        "-i", str(source), "-frames:v", str(frames), "-vf", "transpose=cclock,crop=224:200:0:16",
        "-f", "rawvideo", "-pix_fmt", "bgr555le", "-"])
    pixels = array.array('H')
    pixels.frombytes(rgb)
    if sys.byteorder != 'little':
        pixels.byteswap()
    if len(pixels) != frames * WIDTH * HEIGHT:
        raise ValueError("Incomplete ending capture")
    # Use separate palettes for the airfield, the blue sky and the evening sky.
    boundaries = (0, *(cuts if cuts is not None else ((34200-33483)//4, (34455-33483)//4)), frames)
    palettes = []
    inks = []
    area = WIDTH * HEIGHT
    for start, stop in zip(boundaries, boundaries[1:]):
        # Keep the evening palette from the moving scene when the result
        # overlays first appear in the reference capture.
        palette_stop = min(stop, 375) if cuts is None else stop
        hist = Counter(pixels[start*area:palette_stop*area])
        palette = quantize(hist)
        palettes.append(bytes(ch for c in palette for ch in (c&31, (c>>5)&31, (c>>10)&31)))
        colors = set(pixels[start*area:stop*area])
        inks.append({c:min(range(16), key=lambda i:distance(c, palette[i])) for c in colors})
    ids = {bytes(64): 0}
    maps = [None,None]
    stream = bytearray()

    def token(data):
        # Reserve a byte for a bank-change command. The Z80 can then blast the
        # entire run using OTIR, even for a full 32-column row.
        remaining = BANK-len(stream)%BANK
        if len(data) >= remaining:
            stream.append(254)
            stream.extend(bytes(remaining-1))
        stream.extend(data)

    for frame in range(frames - blank_tail):
        pal = sum(frame >= edge for edge in boundaries[1:-1])
        if frame == boundaries[pal]:
            token(bytes((252,))+palettes[pal])
        image = bytes(map(inks[pal].__getitem__, pixels[frame*area:(frame+1)*area]))
        if cuts is None and frame >= 375:
            # The native LAP score returns at the top as the message disappears.
            # Its value belongs to this INP. Retain the unobstructed sky there.
            image = bytes(map(inks[pal].__getitem__, pixels[374*area:374*area+16*WIDTH])) + image[16*WIDTH:]
        names = [BASE_TILE] * (26*32)
        for y in range(HEIGHT//8):
            for x in range(WIDTH//8):
                pos=(y*WIDTH+x)*8
                tile=b''.join(image[pos+i*WIDTH:pos+i*WIDTH+8] for i in range(8))
                names[y*32+2+x]=BASE_TILE+ids.setdefault(tile,len(ids))
        prior = maps[frame%2]
        for row in range(26):
            col = 0
            while col < 32:
                if prior is not None and prior[row*32+col] == names[row*32+col]:
                    col+=1
                    continue
                start=col
                while col+1<32 and (prior is None or prior[row*32+col+1]!=names[row*32+col+1]):
                    col+=1
                count=col-start+1
                token(struct.pack('<BH',count*2,row*128+start*2)+
                      struct.pack(f'<{count}H',*names[row*32+start:row*32+col+1]))
                col+=1
        token(bytes((0,)))
        maps[frame%2]=names
    if blank_tail:
        # 255 blanks both planes. The decoder counts down every field.
        token(bytes((255, 4*blank_tail - 1)))
    token(bytes((253,)))
    if len(ids)>4096:
        raise ValueError(f"{len(ids)} patterns exceed the airport's unused VRAM")
    sheet=pattern_sheet(ids)
    destination.write_bytes(zlib.compress(struct.pack('<I',len(sheet))+sheet+stream,9))
    print(f"{frames} frames, {len(ids)} patterns, {len(stream)} map bytes, {destination.stat().st_size} bytes compressed")

if __name__=='__main__':
    convert(Path(sys.argv[1]),Path(sys.argv[2]))
