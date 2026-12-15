"""Turn isolated arcade commands into separate VGM voices for simultaneous playback."""
import argparse
from collections import defaultdict
import csv
import gzip
import json
from pathlib import Path
import struct
import tempfile
import zipfile
import zlib

from opl4_vgm import build_bank, convert, read_events, write_vgm

MUSIC = (0x50, 0x51, 0x52, 0x53, 0x54, 0x55, 0x59)
# Identify the repeat by the notes of the four FM parts and the PCM percussion.
# A repeated riff is insufficient: the full subsequent passage must match as well.
def notes(events):
    fm, pcm, bank = bytearray(256), bytearray(14), 0
    result = []
    for t, kind, reg, val in events:
        if kind == 0:
            prev, fm[reg] = fm[reg], val
            if reg in (0xb0, 0xb1, 0xb2, 0xb6) and not prev & 32 and val & 32:
                result.append((t, (reg, fm[reg-16], val)))
        elif kind == 2:
            pcm[reg] = val
        elif kind == 4:
            bank = val
        elif kind == 3 and reg == 5:
            result.append((t, (reg, pcm[2], pcm[3], pcm[4], bank & 3)))
    return result


def repeat_points(events):
    attacks = notes(events)
    values = [v for _, v in attacks]
    groups = defaultdict(list)
    for i in range(len(values)-40):
        groups[tuple(values[i:i+40])].append(i)
    for i in range(len(values)-80):
        for j in groups[tuple(values[i:i+40])]:
            period = j-i
            n = len(values)-j-3
            if period < 40 or n < max(64, period//2) or values[i:i+n] != values[j:j+n]:
                continue
            delta = [attacks[j+k][0]-attacks[i+k][0] for k in range(0, n, 7)]
            if max(delta)-min(delta) <= 850:
                # Preserve the entire introduction. Enter the loop just before the
                # first coincident chip writes rather than half way through a note.
                return max(0, attacks[i][0]-250), attacks[j][0]-250
    raise ValueError("No se encontró repetición verificable en esta captura")


def group(cue):
    if 0x50 <= cue < 0x60: return 0
    if cue < 0x20: return 1
    if cue >= 0x70: return 3
    return 4 if cue == 0x37 else 2


def owns(cue, port, reg):
    lane = group(cue)
    if port == 2:
        if not 8 <= reg < 0xf8: return False
        slot = (reg-8)%24
        if lane == 0: return slot in (2,3,4,5)
        if lane == 3: return slot in (0,1)
        return (lane,slot) in ((2,6),(4,5))
    if port != 0 or lane not in (0,1): return False
    if reg in (8,0xbd): return lane == 0
    if 0xa0 <= reg <= 0xc8:
        channel = reg & 15
    elif reg >= 0x20:
        slot = reg & 31
        if slot%8 >= 6 or slot >= 24: return False
        channel = 3*(slot//8) + slot%8%3
    else:
        return False
    return (channel <= 6 or cue >= 0x58) if lane == 0 else channel in (7,8)


def compact(writes, loop):
    """Merge shadowed writes within one playback tick, retaining gate edges."""
    previous = {}
    pending = {}
    known_tones = {}
    tick = -1
    for t, port, reg, val in writes:
        q = round(t*240/44100)
        if loop is not None and t >= loop:
            yield from pending.values()
            pending.clear()
            previous.clear()
            known_tones.clear()
            loop = None
        if q != tick:
            yield from pending.values()
            pending.clear()
            tick = q
        key = (port,reg)
        old = previous.get(key,-1)
        is_tone = port==2 and 8<=reg<32
        is_gate = ((port==0 and 0xb0<=reg<=0xb8 and ((old^val)&32))
                   or (port==2 and 0x68<=reg<0x80 and ((old^val)&0x80)))
        if is_tone and reg!=13 and known_tones.get(reg)==val:
            continue
        if is_tone or is_gate:
            yield from pending.values()
            pending.clear()
            yield t,port,reg,val
            if is_tone: known_tones[reg]=val
        else:
            pending.pop(key,None)
            pending[key] = (t,port,reg,val)
        previous[key] = val
    yield from pending.values()


def stream(writes, end, loop):
    # Quantize timestamps to the nearest quarter VBlank. The stream itself uses
    # standard VGM D0, 61 and 66 commands with waits in 44.1 kHz samples.
    out = bytearray()
    position, loop_offset = 0, None
    def wait(t):
        nonlocal position
        target = round(round(t * 240 / 44100) * 44100 / 240)
        while target > position:
            span = min(target-position, 16383)
            out.extend(struct.pack('<BH', 0x61, span))
            position += span
    for t, port, reg, val in compact(writes,loop):
        if loop is not None and loop_offset is None and t >= loop:
            wait(loop)
            loop_offset = len(out)
        wait(t)
        out.extend((0xd0, port, reg, val))
    wait(end)
    out.append(0x66)
    return out, loop_offset


def opening_interval(path):
    # START can occur at a different time in each INP. The bank robbery starts
    # six frames before the first $21 and ends at the first race theme ($52).
    with path.open() as f:
        commands = list(csv.DictReader(f, delimiter="\t"))
    start = next((int(row["frame"])-6 for row in commands if int(row["command"])==0x21), None)
    race = next((row for row in commands if int(row["command"])==0x52), None)
    if start is None or race is None or abs(int(race["frame"])-start-940) > 4:
        raise ValueError("La apertura completa requiere una partida que muestre el atraco hasta la salida.")
    # The first $52 writes its FM attack during this very frame. Its exact bus
    # timestamp separates the two scenes even when both round to the same VGM tick.
    return round(start * 0.0165 * 44100), int(race["sample"])


def opening_writes(cache, bank):
    start, end = opening_interval(cache / "full/events.tsv")
    initial = {}
    opening = []
    for t,port,reg,val in convert(read_events(cache/'full/events'),bank):
        if t >= end: break
        if t < start: initial[port,reg] = val
        else: opening.append((t-start,port,reg,val))
    touched = {(port,reg) for _,port,reg,_ in opening}
    opening = [(0,port,reg,val) for (port,reg),val in initial.items() if (port,reg) in touched] + opening
    # This is the complete opening mix, including the five sampled SCC voices.
    # End held notes even when the picture or the next asset upload takes longer.
    gates = {}
    for _,port,reg,val in opening:
        if port==0 and 0xb0<=reg<=0xb8:
            gates[port,reg] = (val, 0x20)
        elif port==2 and 0x68<=reg<=0x6e:
            gates[port,reg] = (val, 0x80)
    for (port,reg),(val,mask) in gates.items():
        if val & mask:
            opening.append((end-start,port,reg,val & ~mask))
    return opening, end-start


def prepare(cache, output, standalone):
    paths = {int(p.parent.name,16):p for p in cache.glob('??/events')}
    for c in (*MUSIC,0x5a,0x5e,0x2a,0x2b,0x73):
        if c not in paths: raise ValueError(f"Falta la orden {c:02X}")
    romdir = Path(__file__).resolve().parents[2] / "original"
    with zipfile.ZipFile(romdir/'citybomb.zip') as rom:
        bank = build_bank(rom.read('787-e01.1k'), (read_events(p) for p in paths.values()))
    standalone.mkdir(parents=True, exist_ok=True)
    packed = bytearray()
    catalog = {}
    for c,p in sorted(paths.items()):
        raw = list(read_events(p))
        if raw[-1][1] != 7: raise ValueError(f"Captura incompleta {c:02x}")
        start = next(t for t,k,r,v in raw if k==5 and v==c)
        converted = list(convert(raw, bank))
        initial = {}
        writes = []
        for t,port,reg,val in converted:
            if not owns(c,port,reg): continue
            if t<start: initial[port,reg]=val
            else: writes.append((t-start,port,reg,val))
        if not writes: continue
        loop = None
        if c in MUSIC:
            a,b = repeat_points(row for row in raw if row[0]>=start)
            loop,end = max(0,a-start), b-start
        else:
            end = writes[-1][0]+735
        # Restore only chip parameters owned by this sound. A previous cue may
        # have left different operators or pitch when the command interrupted it.
        touched = {(port,reg) for t,port,reg,val in writes}
        initial = [(0,port,reg,val) for (port,reg),val in initial.items() if (port,reg) in touched]
        writes = initial + [row for row in writes if row[0]<end]
        cue, rel = stream(writes,end,loop)
        catalog[f'{c:02x}'] = dict(offset=len(packed), size=len(cue), loop=rel, lane=group(c),
                                     samples=end, loop_sample=loop)
        packed.extend(cue)
        with tempfile.TemporaryDirectory() as tmp:
            vgm = Path(tmp)/'pista.vgm'
            write_vgm(vgm, writes, bank, end, f'City Bomber - {c:02X}', loop)
            (standalone/f'{c:02x}.vgz').write_bytes(gzip.compress(vgm.read_bytes(),mtime=0))
    # The non-interactive opening runs from the bank robbery to the starting
    # grid. Use the actual mix of the replay here, including the footsteps and
    # getaway car, and stop immediately if the player skips the scene.
    opening, length = opening_writes(cache, bank)
    cmd, _ = stream(opening, length, None)
    catalog['5c'] = dict(offset=len(packed),size=len(cmd),loop=None,lane=0,samples=length,loop_sample=None)
    packed.extend(cmd)
    write_vgm(standalone/'apertura.vgz', opening, bank, length, 'City Bomber - Bank robbery')
    output.mkdir(parents=True, exist_ok=True)
    (output/'ondas.zlib').write_bytes(zlib.compress(bank.image,9))
    (output/'secuencias.zlib').write_bytes(zlib.compress(packed,9))
    (output/'pistas.json').write_text(json.dumps(dict(cues=catalog),indent=2)+'\n')
    print(f"{len(catalog)} órdenes VGM, {len(packed)} bytes de secuencias, {len(bank.image)} bytes de ondas")
if __name__ == '__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('cache','output','standalone'): parser.add_argument(name,type=Path)
    a=parser.parse_args()
    prepare(a.cache,a.output,a.standalone)
