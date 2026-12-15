"""Export the manual's vehicle and pickup key from a local 'make arcade' build."""
import re
from pathlib import Path

from PIL import Image

manual = Path(__file__).resolve().parents[1]
build = manual.parents[1] / "v9990/build/arcade"
rom = (build / "citybomber.rom").read_bytes()
symbols = {name: int(addr, 16) for addr, name in re.findall(
    r"^00:([0-9A-Fa-f]+)[ X]+(\w+)$", (build / "citybomber.lst").read_text(), re.M)}


def asset(name):
    return symbols[name + "Bank"] * 16384 + symbols[name + "Ptr"] - 32768


def fixed(name, size):
    offset = symbols[name] - 16384
    return rom[offset:offset + size]


palette = fixed("PaletteData", 96) + fixed("RivalColors", 96)


def render(name, sheet, parts, bank):
    """Composite 16 x 16 P1 patterns from a sheet with 128 bytes per scanline."""
    pic = Image.new("RGBA", (80, 96))
    for left, top, tile in parts:
        base = asset(sheet) + tile // 16 * 2048 + tile % 16 * 8
        for y in range(16):
            for x in range(16):
                pair = rom[base + y * 128 + x // 2]
                ink = (pair if x % 2 else pair >> 4) & 15
                if ink:
                    start = (16 * bank + ink) * 3
                    rgb = tuple(round(c * 255 / 31) for c in palette[start:start + 3])
                    pic.putpixel((left + x, top + y), rgb)
    pic = pic.crop(pic.getbbox())
    pic.resize((pic.width * 8, pic.height * 8), Image.Resampling.NEAREST).save(
        manual / "img" / f"guide-{name}.png")


def quad(name, sheet, tile, bank=1, count=4):
    render(name, sheet, [(i % 2 * 16, i // 2 * 16, tile + i) for i in range(count)], bank)


# RivalStyles gives the palette and first pattern for the straight pose.
styles = fixed("RivalStyles", 10)
for i, name in enumerate(("blue", "green", "purple", "ochre", "red")):
    attr, tile = styles[i * 2:i * 2 + 2]
    quad(name, "RivalPatterns" if i else "BlueTurns", tile - (176 if i else 128), attr >> 6)

for i, name in enumerate(("engine", "wings", "saws", "bazooka")):
    quad(name, "Cars", 107 + i, count=1)
quad("tanker", "Cars", 48, symbols["TruckColor"] >> 6, 12)
quad("pursuit", "RoadActors2", 68 - 48)
quad("police", "FreewayPolice", 0)

# The city sheet holds rotor pose 3, with each strip trimmed independently.
pose = symbols["ActorLogicBank"] * 16384 + symbols["HeliPose3"] - 32768
parts = [tuple(rom[p:p + 3]) for p in range(pose + 2, pose + 2 + 3 * rom[pose + 1], 3)]
render("heli", "HeliLast", [(x, y, tile - 240) for x, y, tile in parts],
       symbols["HeliPalette"] >> 6)
