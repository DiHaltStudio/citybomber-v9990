"""Verify the complete MoonSound VGM against a MAME bus capture and the World PCM ROM."""
import argparse
import gzip
import struct
from collections import Counter
from itertools import chain
from pathlib import Path
from zipfile import ZipFile

from opl4_vgm import INIT, OPL4_CLOCK, RAM_BASE, build_bank, convert, pcm_address, read_events


def word(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


def verify(capture, path, rom):
    with ZipFile(rom) as source:
        pcm = source.read("787-e01.1k")
    bank = build_bank(pcm, [read_events(capture)])
    data = path.read_bytes()
    if data[:2] == b"\x1f\x8b":
        data = gzip.decompress(data)
    assert data[:4] == b"Vgm " and word(data, 4) + 4 == len(data)
    assert word(data, 8) == 0x171 and word(data, 0x60) == OPL4_CLOCK
    gd3 = 0x14 + word(data, 0x14)
    assert data[gd3:gd3 + 4] == b"Gd3 " and gd3 + 12 + word(data, gd3+8) == len(data)
    ptr = 0x34 + word(data, 0x34)
    assert data[ptr:ptr+3] == b"\x67\x66\x87" and word(data, ptr+11) == 0
    size = word(data, ptr+3)
    image = data[ptr+15:ptr+7+size]
    assert size == len(image) + 8 and len(image) == word(data, ptr+7)
    assert image == bank.image
    for a, tone in bank.samples.items():
        h = 12 * (tone-384)
        address = int.from_bytes(image[h:h+3], "big") - RAM_BASE
        length = (-int.from_bytes(image[h+5:h+7], "big")) & 65535
        assert image[h+3:h+5] == b"\x00\x00"
        raw = pcm[a:a+bank.lengths[a]]
        assert not any(v & 128 for v in raw)
        if a+len(raw) < len(pcm) and (a+len(raw)) % 0x20000:
            assert pcm[a+len(raw)] & 128
        expected = bytes(2*((v & 127)-64) & 255 for v in raw) or b"\x00"
        assert image[address:address+length] == expected
    for samples, tone in bank.waves.items():
        h = 12 * (tone-384)
        wave = int.from_bytes(image[h:h+3], "big") - RAM_BASE
        assert image[wave:wave+32] == samples and image[h+3:h+7] == b"\x00\x00\xff\xe0"
    ptr += size + 7
    elapsed = 0
    writes = Counter()
    duration = word(data, 0x18)
    expected = chain(((0, *w) for w in INIT), convert(read_events(capture), bank))
    while data[ptr] != 0x66:
        cmd = data[ptr]
        ptr += 1
        if cmd == 0xd0:
            p, r, v = data[ptr:ptr+3]
            assert (elapsed, p, r, v) == next(expected)
            writes[p] += 1
            ptr += 3
        elif cmd == 0x61:
            elapsed += int.from_bytes(data[ptr:ptr+2], "little")
            ptr += 2
        elif 0x70 <= cmd <= 0x7f:
            elapsed += cmd - 0x6f
        else:
            raise ValueError(f"Comando {cmd:02x} en VGM 0x{ptr-1:x}")
    tail = next(expected, None)
    assert tail is None or tail[0] > duration
    assert elapsed == duration and ptr+1 == gd3
    regs = bytearray(14)
    banks = 0
    triggered = Counter()
    for t, k, r, v in read_events(capture):
        if k == 4:
            banks = v
        elif k in (2, 3):
            if k == 2:
                regs[r] = v
            if r in (5, 11):
                triggered[pcm_address(regs, banks, int(r == 11))] += 1
    assert k == 7 and t == elapsed
    print(f"{duration} muestras de tiempo, {dict(writes)} escrituras nativas por puerto; "
          f"{len(bank.pcm_starts)} muestras originales, {len(triggered)} direcciones disparadas, "
          f"{sum(triggered.values())} disparos PCM, {len(bank.waves)} ondas SCC, "
          f"{len(image)} bytes de SRAM verificados.")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("capture", type=Path)
    p.add_argument("vgm", type=Path)
    p.add_argument("--rom", type=Path, default=Path(__file__).resolve().parents[2] / "original/citybomb.zip")
    a = p.parse_args()
    verify(a.capture, a.vgm, a.rom)
