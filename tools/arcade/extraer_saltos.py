"""Extract the player, equipment and pickup SAT graphics from archived MAME dumps."""
import argparse
import json
import struct
import zlib
from pathlib import Path

from exportar import palette_rgb, pattern, sprite_records

# Zoom is encoded as 128-height in the original car descriptor.
FRAMES = (3306, 3308, 3314, 3958, 3965, 3968, 3972, 3974, 3977, 3980, 3983, 3985)


def compose(folder, frame, slots, pickup=False):
    chars = (folder / f"{frame}-chars.bin").read_bytes()
    palette = palette_rgb((folder / f"{frame}-palette.bin").read_bytes())
    records = [r for r in sprite_records((folder / f"{frame}-sprites.bin").read_bytes()) if r[0] in slots]
    anchor = next(r for r in records if r[0] == (152 if pickup else 139))
    anchor_x = anchor[7] - 16 + anchor[12] // 2
    anchor_y = 256 - anchor[6] - anchor[11] // 2 if pickup else 178
    painted = {}
    for rec in sorted(records, key=lambda r: -r[1]):
        slot, priority, code, w, h, bank, x, y, fx, fy, zoom, sw, sh = rec
        art = pattern(chars, palette, code, w, h, bank)
        for dst_y in range(sh):
            sy = dst_y*h//sh
            if fy: sy = h-1-sy
            for dst_x in range(sw):
                sx = dst_x*w//sw
                if fx: sx = w-1-sx
                i=(sy*w+sx)*4
                red, green, blue, alpha=art[i:i+4]
                if alpha:
                    out_x = y - 16 + dst_y - anchor_x
                    out_y = 255 - x - dst_x - anchor_y
                    painted[out_x,out_y]=(red>>3) | ((green>>3)<<5) | ((blue>>3)<<10)
    x0, y0 = min(x for x,y in painted), min(y for x,y in painted)
    w=max(x for x,y in painted)-x0+1
    h=max(y for x,y in painted)-y0+1
    inks=[painted.get((x0+x,y0+y),65535) for y in range(h) for x in range(w)]
    return dict(frame=frame, height=128-anchor[10], x=x0, y=y0, w=w, h=h,
                rgb555=struct.pack(f">{len(inks)}H",*inks).hex())


def explosion(dumps):
    result = bytearray()
    for index, frame in enumerate((4240, 4248, 4256, 4268)):
        source = (dumps / f"{frame}-chars.bin").read_bytes()
        palette = palette_rgb((dumps / f"{frame}-palette.bin").read_bytes())
        sat = sprite_records((dumps / f"{frame}-sprites.bin").read_bytes())
        record = next(r for r in sat if r[0]==139)
        _, _, code, width, height, bank, _, _, flip_x, flip_y, zoom, _, _ = record
        assert (code, width, height, zoom) == (90+index,32,32,128)
        inks = pattern(source,palette,code,width,height,bank)
        for y in range(32):
            for x in range(32):
                sx = y if flip_x else 31-y
                sy = 31-x if flip_y else x
                pos = 4*(sy*32+sx)
                r,g,b,alpha = inks[pos:pos+4]
                color = ((r>>3)|((g>>3)<<5)|((b>>3)<<10)) if alpha else 65535
                result.extend(struct.pack(">H",color))
    return result


def return_chassis(dumps, water_stage):
    """Eight upright/turn 32px patterns + the two flashing native palettes."""
    sprites = (dumps / "4282-sprites.bin").read_bytes()
    player = next(r for r in sprite_records(sprites) if r[0] == 139)
    if (player[2], player[10]) != (61, 33):
        raise ValueError("Expected player re-entry at frame 4282 of the two-stage replay")
    chars = (dumps / "4282-chars.bin").read_bytes()
    colors = (dumps / "4282-palette.bin").read_bytes()[1::2]
    # The standard stage 2 dump contains the water tiles before the first
    # submersion. Descriptors $60DA/$68DA/$70DA address codes 108..110.
    water = water_stage.read_bytes()
    if len(water) != 77824:
        raise ValueError("Expected chars, SAT and palette for the country course")
    return (chars[56*512:64*512] + colors[:64] + water[108*512:111*512]
            + water[69632+13*64+1:69632+14*64:2])


def skid_chassis(dumps):
    """The player switches the eight 32px turn patterns at character 56."""
    art = bytearray()
    for frame in (3599, 3415, 3720, 3954):  # ground, raised, wings, raised wings
        chars = (dumps / f"{frame}-chars.bin").read_bytes()
        sat = (dumps / f"{frame}-sprites.bin").read_bytes()
        player = next(r for r in sprite_records(sat) if r[0] == 139)
        if len(chars) != 65536 or not (56 <= player[2] <= 63 and player[10] == 128):
            raise ValueError(f"Expected a full-size player at frame {frame}")
        art.extend(chars[56*512:64*512])
    colors = (dumps / "3599-palette.bin").read_bytes()[1::2]
    return bytes(art) + colors[:32]


if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dumps",type=Path)
    parser.add_argument("output",type=Path)
    parser.add_argument("--explosion", action="store_true")
    parser.add_argument("--skid-chassis", action="store_true")
    parser.add_argument("--return-chassis", action="store_true")
    parser.add_argument("--water-stage", type=Path)
    args=parser.parse_args()
    if args.skid_chassis:
        args.output.write_bytes(zlib.compress(skid_chassis(args.dumps), 9))
        raise SystemExit
    if args.return_chassis:
        if not args.water_stage:
            parser.error("--return-chassis requires --water-stage")
        args.output.write_bytes(zlib.compress(return_chassis(args.dumps, args.water_stage), 9))
        raise SystemExit
    if args.explosion:
        args.output.write_bytes(zlib.compress(explosion(args.dumps),9))
        raise SystemExit
    poses=[compose(args.dumps,f,{139}) for f in FRAMES]
    ground = {name: compose(args.dumps, frame, {139})
              for name, frame in (("Raised", 3415), ("Wings", 3720), ("RaisedWings", 3954))}
    data=dict(poses=poses,pickup=compose(args.dumps,3700,{152},True),ground=ground)
    args.output.write_bytes(zlib.compress(json.dumps(data).encode(),9))
