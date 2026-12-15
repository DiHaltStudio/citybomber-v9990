"""Generate scaled highway chassis from the World-set 32x32 graphics at $9992."""
import struct
import zlib
from pathlib import Path

from arcade_art import distance, put_sprite, sprite_strips

# Midpoints keep the size within two pixels of the arcade's 17..32px range.
DIVISORS = (144, 176, 208, 240)
DIRECTIONS = (0,1,2,3,4,15,14,13,8,9,10,11,12,7,6,5)
# Separate lower and upper buses in P1. The last page follows the tunnel row cache.
VRAM_PAGES = (*range(0x01800,0x08000,2048), *range(0x10000,0x18000,2048),0x4a000)


def paint(raw, inks, chassis, heading, divisor):
    desc = DIRECTIONS[heading]
    start = (8*chassis + (desc & 7))*512
    side = round(32*(65536*128//divisor+0x2ab)/65536)
    # $D6F8 fixes the board Y corner at 112, even while the 32px pattern
    # shrinks. Slot 139 board X is 65/68/70/71 at these four exact divisors.
    board_x = {144:65,176:68,208:70,240:71}[divisor]
    top = 256-board_x-side-178
    pixels = {}
    for y in range(side):
        for x in range(side):
            native = (x*32//side)*32 + (side-1-y)*32//side
            if desc & 8:
                native = 1023-native
            pair = raw[start+native//2]
            ink = pair >> 4 if not native&1 else pair & 15
            if ink:
                pixels[x-16,y+top] = inks[ink]
    return sprite_strips(pixels)


def pages(out, resources):
    raw = zlib.decompress((resources / "patinazo.zlib").read_bytes())
    if len(raw) != 4*8*512 + 32:
        raise ValueError("Incomplete native player patterns")
    palette = [r|(g<<5)|(b<<10) for r,g,b in struct.iter_unpack("3B",(out/"palette.bin").read_bytes()[48:96])]
    inks = [0] + [min(range(1,16),key=lambda p:distance(c&32767,palette[p]))
                  for c in struct.unpack_from(">16H",raw,len(raw)-32)[1:]]
    sheets, poses = [], []
    for divisor in DIVISORS:
        for chassis in range(4):
            for heading in range(16):
                strips = paint(raw,inks,chassis,heading,divisor)
                wanted = {pixels for _,pixels,_ in strips}
                page = next((p for p,tiles in enumerate(sheets) if len(tiles.keys()|wanted) <= 16),len(sheets))
                if page == len(sheets):
                    sheets.append({})
                tiles = sheets[page]
                # JumpDraw consumes piece count, cache tag, and {dy,tile,dx}.
                data = [len(strips), 128+page]
                for dy,pixels,dx in strips:
                    data.extend((dy&255,32+tiles.setdefault(pixels,len(tiles)),dx&255))
                poses.append(bytes(data))
    if len(sheets)>len(VRAM_PAGES):
        raise ValueError(f"{len(sheets)} scaled chassis pages exceed freeway VRAM")
    result=[]
    for tiles in sheets:
        buf=bytearray(2048)
        for block,index in tiles.items():
            put_sprite(buf,index,block)
        result.append(bytes(buf))
    return result,poses


def pack_page(data):
    """Literal runs and in-page LZ matches. Every page resets the 2 KiB history."""
    from collections import defaultdict
    previous = defaultdict(list)
    copies = []
    for pos in range(len(data)):
        key=data[pos:pos+3]
        best=0
        distance=0
        for other in reversed(previous[key]):
            length=3
            while length<18 and pos+length<len(data) and data[pos+length]==data[other+length]:
                length+=1
            if length>best:
                best,distance=length,pos-other
                if length==18 or pos+length==len(data):
                    break
        copies.append((best,distance))
        previous[key].append(pos)
    costs=[0]*(len(data)+1)
    choices=[None]*len(data)
    for pos in range(len(data)-1,-1,-1):
        literals=min(range(1,min(127,len(data)-pos)+1),key=lambda n:1+n+costs[pos+n])
        costs[pos]=1+literals+costs[pos+literals]
        choices[pos]=(literals,0)
        longest,offset=copies[pos]
        for n in range(3,longest+1):
            if 2+costs[pos+n]<costs[pos]:
                costs[pos]=2+costs[pos+n]
                choices[pos]=(n,offset)
    stream=bytearray()
    pos=0
    while pos<len(data):
        count,offset=choices[pos]
        if offset:
            distance=offset-1
            stream.extend((128|((count-3)<<3)|(distance>>8),distance&255))
        else:
            stream.append(count)
            stream.extend(data[pos:pos+count])
        pos+=count
    stream.append(0)
    return bytes(stream)


def pack_freeway_player(out, place, resources):
    sheets,poses=pages(out,resources)
    lines=["FreewayPlayerPoseTable:"]
    lines += [f"        dw FreewayPlayerPose{i}" for i in range(len(poses))]
    for i,pose in enumerate(poses):
        lines += [f"FreewayPlayerPose{i}:","        db "+",".join(str(x) for x in pose)]
    (out/"freeway_player_poses.inc").write_text("\n".join(lines)+"\n")
    compressed=[pack_page(sheet) for sheet in sheets]
    stream=b"".join(compressed)
    bank, pointer=place("FreewayPlayerPacked",stream,descriptors=False)
    offset=pointer-0x8000
    table=["FreewayPlayerLoads:"]
    for address,data in zip(VRAM_PAGES,compressed):
        table.extend((f"        db {bank+offset//16384},{address>>16}",
                      f"        dw {0x8000+offset%16384},{address&65535}"))
        offset+=len(data)
    table.extend(("        db 0","FreewayPlayerBlits:"))
    for address in VRAM_PAGES[:len(sheets)]:
        y = (address & 0x3ffff) // 128
        table.append(f"        db {y>>8},{y&255},{2 if address>=0x40000 else 0}")
    # IDs 29..31 are the three remaining slots below the chassis window.
    # The other low slots contain the scaled pickup icons.
    import json
    gun=json.loads(zlib.decompress((resources/"armamento.zlib").read_bytes()))
    palette=[r|(g<<5)|(b<<10) for r,g,b in struct.iter_unpack("3B",(out/"palette.bin").read_bytes()[48:96])]
    small=bytearray(2048)
    gun_names=(("Mount",False),("MountTurn",True),("MountTurn",False))
    parts=[]
    for slot,(name,mirror) in enumerate(gun_names):
        colors=struct.unpack(">256H",bytes.fromhex(gun[name]["pixels"]))
        inks=[0 if c==65535 else min(range(1,16),key=lambda p:distance(c,palette[p])) for c in colors]
        pose=[]
        for side in (16,10):
            image={}
            for y in range(side):
                for x in range(side):
                    sx=((side-1-x) if mirror else x)*16//side
                    ink=inks[(y*16//side)*16+sx]
                    if ink:
                        image[x,y]=ink
            (dy,block,dx),=sprite_strips(image)
            pose.append((dx,dy))
            if side==10:
                put_sprite(small,slot,block)
        parts.append(pose)
    # Board corner of fitted barrel at four divisors from SAT132. At 1:1
    # its unrotated box begins at (72,120); the vertical screen is ROT270.
    names=("MountTile","MountLeftTile","MountRightTile")
    table.append("FreewayGunParts:")
    for tier,(board_x,board_y,native_size) in enumerate(((72,119,14),(74,117,12),(75,116,10),(75,116,9))):
        side=16 if tier==0 else 10
        for direction,pose in enumerate(parts):
            dx,dy=pose[int(tier!=0)]
            k=(native_size-side)//2
            tile=names[direction] if tier==0 else str(29+direction)
            table.append(f"        db {tile},{(board_y-128+dx+k)&255},{(255-board_x-native_size-178+dy+k)&255}")
    gear=bytes(c for y in range(16) for c in small[y*128:y*128+24])
    place("FreewayPlayerGun",gear,descriptors=False,alignment=512)
    (out/"freeway_player_load.inc").write_text("\n".join(table)+"\n")
    print(f"Freeway player: {len(sheets)} P1 pages, {len(stream)} bytes compressed.")
