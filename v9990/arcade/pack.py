"""Lay out an ASCII16 data window and emit fixed-bank loader descriptors.

Bank zero is reserved for assembled engine code. ``data`` begins at bank 1;
``place`` translates its offset into an ASCII16 bank and CPU address at $8000.
Resource descriptors contain bank/address/size triples and a zero terminator.
Alignment is part of the runtime ABI: a 128-byte cached road row must never
straddle a mapper boundary, and dictionary banks are addressed directly.

The final assembler overlays ActorLogic and PlayerArt with executable code.
Do not treat their zero-filled reservations as unused cartridge space.
"""
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from cattle import pack_cattle
from helicopter import pack_helicopter
from roadside import pack_roadside
from trucks import pack_trucks
from volcano import pack_volcano
from ending import pack_ending
from freeway_player import pack_freeway_player
from freeway import pack_freeway
from studio import pack_studio
from audio_pack import pack_audio
from grass import grass_patterns
from traffic import rival_colors, straight_intervals, turn_patterns
from progress import pack_progress
from world_ground import pack_world_ground

out = Path(sys.argv[1])
data = bytearray()
symbols = []
bank_size = 16384
bank_gaps = []


def place(name, raw, aligned=False, descriptors=True, *, alignment=1):
    boundary = bank_size if aligned else alignment
    padding = -len(data) % boundary
    if padding:
        bank_gaps.append((len(data), padding))
        data.extend(bytes(padding))
    offset = len(data)
    bank = 1 + offset // bank_size
    address = 0x8000 + offset % bank_size
    symbols.extend((f"{name}Bank equ {bank}", f"{name}Ptr equ {address}"))
    chunks = []
    while raw:
        size = min(bank_size - len(data) % bank_size, len(raw))
        chunks.append((1 + len(data) // bank_size, 0x8000 + len(data) % bank_size, size))
        data.extend(raw[:size])
        raw = raw[size:]
    if descriptors:
        symbols.append(f"{name}Chunks:")
        for page, pointer, size in chunks:
            symbols.extend((f"        db {page}", f"        dw {pointer},{size}"))
        symbols.append("        db 0")
    return bank, address


resources = Path(__file__).resolve().parents[1] / "recursos"
rivals, colors = rival_colors(out)
pack_trucks(out, resources, colors)
for name, filename in (("Logo", "title.bin"), ("TitleMap", "title-map.bin"),
                       ("Cars", "sprites.bin"), ("Font", "hud.bin"),
                       ("Explosion", "explosion.bin")):
    place(name, (out / filename).read_bytes())
place("GrassChars", grass_patterns(out))
blue_turns = turn_patterns(out)
place("BlueTurns", blue_turns)
place("RivalPatterns", rivals)
(out / "rival_colors.bin").write_bytes(colors)
pack_progress(place, out)
pack_cattle(out, place, resources)
pack_helicopter(out, place, resources, blue_turns, rivals)
pack_roadside(out, place, resources)
for filename in ("actor07-fase2.bin", "actor07-fase4.bin"):
    (out / filename).write_bytes((resources / filename).read_bytes())
pack_volcano(out, place, resources, blue_turns, rivals)
# game.asm fills these adjacent bank windows with assembled code and pose tables.
place("ActorLogic", bytes(bank_size), True, descriptors=False)
place("PlayerArt", bytes(bank_size), True, descriptors=False)
pack_ending(place, resources, out)
gates = (0x7f00, 0x7300, 0x3200, 0x9700, 0x9900)
for stage, gate in enumerate(gates, 1):
    suffix = "" if stage == 1 else str(stage)
    def stage_asset(label, filename, aligned=False, descriptors=True):
        place(label + suffix, (out / f"{filename}{suffix}.bin").read_bytes(), aligned, descriptors)
    if stage != 3:
        stage_asset("Road", "road")
    if stage != 5:
        stage_asset("RoadMap", "map")
    # Each 128-byte row must fit wholly in one CPU mapper window.
    place("RoadCache" + suffix, (out / f"roadcache{suffix}.bin").read_bytes(),
          descriptors=False, alignment=128)
    stage_asset("RowDict", "rows", True, descriptors=False)
    stage_asset("RowOrder", "order", True, descriptors=False)
    if stage == 5:
        # The volcanic tyre map leaves less room before the ranch tiles.
        # Store the 8 KiB name table in the spare part of the last order bank.
        stage_asset("RoadMap", "map")
    pack_world_ground(place, resources, stage, suffix)
    if stage == 3:
        # The freeway tiles fit in the unused end of the freeway face bank.
        stage_asset("Road", "road")
    traffic_data = (resources / f"enemigos{stage}.bin").read_bytes()
    if not bank_size < len(traffic_data) <= 5 * bank_size:
        raise ValueError(f"Stage {stage} traffic dictionary exceeds its bank window")
    place(f"Enemy{stage}", straight_intervals(traffic_data), True, descriptors=False)
    count = (out / f"order{suffix}.bin").stat().st_size // 4
    if count != gate // 8 + 6:
        raise ValueError(f"Stage {stage} row and material maps do not reach the gate at {gate}")
    symbols.append(f"RouteLength{suffix} equ {gate}")
pack_audio(resources, place, symbols)
pack_studio(out, place, resources)
pack_freeway(out, place, resources, blue_turns, rivals)
pack_freeway_player(out, place, resources)
hedge_counts = []
for stage in (2, 5):
    scenery = (out / f"hedge{stage}-positions.bin").read_bytes()
    count = len(scenery) // 4
    hedge_counts.append(count)
    if count > 176:
        raise ValueError(f"Too many background hedges in stage {stage}")
    if count:
        restore = (out / f"hedge{stage}-restore.bin").read_bytes()
        if len(restore) != count * 32:
            raise ValueError("Incomplete hedge restore rows")
        if len(data) % bank_size + len(restore) > bank_size:
            place(f"HedgeRestore{stage}", restore, True, descriptors=False)
        else:
            place(f"HedgeRestore{stage}", restore, descriptors=False)
    else:
        symbols.extend((f"HedgeRestore{stage}Ptr equ 0", f"HedgeRestore{stage}Bank equ 0"))
(out / "ranch-experiment.inc").write_text(
    f"HedgeCount2 equ {hedge_counts[0]}\nHedgeCount5 equ {hedge_counts[1]}\n"
    f"RanchDecorCount equ {max(hedge_counts)}\n")
# B3 BD16 packs 0GGGGGRR RRRBBBBB, low byte first. Store complete
# scanlines in mapper padding and let the MSX add the black side margins.
width, height = 302, 424
cover = subprocess.check_output([
    "ffmpeg", "-v", "error", "-i", str(resources / "cover.jpeg"),
    "-vf", f"scale={width}:{height}:flags=lanczos",
    "-frames:v", "1", "-f", "rawvideo", "-pix_fmt", "rgb24", "-",
])
if len(cover) != width * height * 3:
    raise ValueError("Incomplete opening cover")
rgb5 = [(v * 31 + 127) // 255 for v in range(256)]
pixels = [(rgb5[g] << 10) | (rgb5[r] << 5) | rgb5[b]
          for r, g, b in zip(cover[::3], cover[1::3], cover[2::3])]
bitmap = b"".join(v.to_bytes(2, "little") for v in pixels)
print(f"Cover: {width}x{height}, {len(set(pixels))} colours in B3 BD16")
stride = 2 * width
# Physical VRAM order for the cold-boot test, independent of bank placement.
margin = bytes(512 - width)
frame = b"".join(margin + bitmap[i:i+stride] + margin for i in range(0, len(bitmap), stride))
(out / "cover-vram.bin").write_bytes(frame[::2] + frame[1::2])
chunks = [f"CoverWidth equ {width}", "CoverChunks:"]
position = 0
for offset, capacity in sorted(bank_gaps, key=lambda gap: -gap[1]):
    if position == len(bitmap):
        break
    rows = min(capacity, len(bitmap) - position) // stride
    if not rows:
        continue
    size = stride * rows
    if offset % bank_size + size > bank_size:
        raise ValueError("Cover rows cross a mapper window")
    data[offset:offset+size] = bitmap[position:position+size]
    chunks.append(f"        db {1 + offset // bank_size},{rows}")
    chunks.append(f"        dw {0x8000 + offset % bank_size}")
    position += size
if position < len(bitmap):
    raise ValueError("The opening cover exceeds the free space in the cartridge")
chunks.append("        db 0")
(out / "cover-chunks.inc").write_text("\n".join(chunks) + "\n")
(out / "banks.inc").write_text("\n".join(symbols) + "\n")
capacity = bank_size
while capacity < len(data) + bank_size:
    capacity *= 2
if capacity > 256 * bank_size:
    raise ValueError(f"The game needs {len(data) + bank_size} bytes; ASCII16 selects at most 256 banks")
print(f"Cartridge uses {len(data) + bank_size:,} of {capacity:,} bytes")
# Read by StudioOpening from the end of bank 255. Some early flash
# cartridges alias ASCII16 banks 128..255 onto the first 2 MiB.
bank_signature = b"CITYBOMBER4M"
signature_offset = capacity - bank_size - 16
if len(data) > signature_offset:
    raise ValueError("No room for the ASCII16 high-bank signature")
data.extend(bytes([255]) * (capacity - bank_size - len(data)))
data[signature_offset:signature_offset+len(bank_signature)] = bank_signature
(out / "banks.bin").write_bytes(data)
