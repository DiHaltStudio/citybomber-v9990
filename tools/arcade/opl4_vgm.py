#!/usr/bin/env python3
"""Convert a City Bomber sound-bus capture to a YMF278B VGM (time in 44100 Hz samples)."""
import argparse
import bisect
import gzip
import math
import re
import struct
import zipfile
from dataclasses import dataclass
from functools import lru_cache
from pathlib import Path

RATE = 44100
ARCADE_CLOCK = 3579545
OPL4_CLOCK = 33868800
RAM_BASE = 0x200000
EVENT = struct.Struct("<IBBH")
INIT = ((1, 5, 3), (2, 2, 0x10), (2, 0xf8, 0), (2, 0xf9, 0))
# The original mixer uses 0.30 for PCM and 0.38 for the SCC's 11-bit bus.
# Match their gain relative to FM on MoonSound, measured with commands 2A/73/01.
PCM_GAIN = 3 * 0.30
SCC_GAIN = 3 * 0.38 * 15 / 128


def read_events(path):
    with Path(path).open("rb") as f:
        while block := f.read(8 * 16384):
            yield from EVENT.iter_unpack(block)


def pcm_address(regs, banks, ch):
    i = 6 * ch
    return ((((banks >> (ch * 2)) & 3) << 17) | ((regs[i + 4] & 1) << 16)
            | (regs[i + 3] << 8) | regs[i + 2])


def active_waves(scc, mask):
    for ch in range(5):
        if mask & (1 << ch):
            base = 32 * min(ch, 3)   # SCC channels 4 and 5 share their wave RAM
            yield bytes(scc[base:base + 32])


@dataclass
class Bank:
    image: bytes
    waves: dict              # signed, 32-byte SCC waveform -> YMF278B tone number
    samples: dict            # physical K007232 start (including slice starts) -> tone number
    lengths: dict            # original 7-bit samples before marker, keyed by start
    pcm_starts: tuple        # the physically distinct samples including unreferenced ones


def build_bank(pcm_rom, traces):
    """Pack each original sample once; headers for slices point into the same bytes."""
    runs = []
    for bank in range(4):
        base = bank << 17
        for m in re.finditer(rb"[\x00-\x7f]+", pcm_rom[base:base + 0x20000]):
            runs.append((base + m.start(), base + m.end()))
    if len(pcm_rom) != 0x80000 or not runs:
        raise ValueError("La ROM del K007232 de City Bomber debe ocupar 512 KiB")
    starts = tuple(a for a, _ in runs)
    slices = set(starts)
    waves = set()
    for events in traces:
        scc = bytearray(128)
        gate = banks = 0
        pcm = bytearray(14)
        for _, k, r, v in events:
            if k == 1:
                if r < 128:
                    scc[r] = v
                    if gate & (0x18 if r >= 96 else 1 << (r >> 5)):
                        raise ValueError("Escritura de forma SCC con canal activo: revisar la captura")
                elif r == 0x8f:
                    gate = v
                    waves.update(active_waves(scc, gate))
            elif k == 4:
                banks = v
            elif k in (2, 3):
                if k == 2:
                    pcm[r] = v
                if r in (5, 11):
                    slices.add(pcm_address(pcm, banks, int(r == 11)))
    count = len(waves) + len(slices)
    if count > 128:
        raise ValueError(f"{count} tonos exceden los 128 índices RAM 384–511")
    image = bytearray(12 * count)
    headers = []

    def tone(data_start, length):
        if not 0 < length <= 65535:
            raise ValueError(f"Longitud de muestra OPL4 fuera de rango: {length}")
        address = RAM_BASE + data_start
        # All samples loop on chip. The converter schedules hard silence for one-shots.
        # AR=15, D1R=D2R=0, RC=15, RR=15. End is the 16-bit two's complement length.
        header = address.to_bytes(3, "big") + struct.pack(">HH", 0, (-length) & 65535)
        headers.append(header + bytes((0, 0xf0, 0, 0xff, 0)))
        return 383 + len(headers)

    decoded = bytes(((i - 64) * 2) & 255 for i in range(256))
    offsets = []
    for a, end in runs:
        offsets.append(len(image))
        image.extend(pcm_rom[a:end].translate(decoded))
    waves = {w: tone(len(image) + i * 32, 32) for i, w in enumerate(sorted(waves))}
    for w in waves:
        image.extend(w)
    # Marker-only trigger (a legal way to stop a PCM voice).
    silence_offset = len(image)
    image.append(0)
    samples, lengths = {}, {}
    for a in sorted(slices):
        i = bisect.bisect_right(starts, a) - 1
        length = max(0, runs[i][1] - a) if i >= 0 else 0
        lengths[a] = length
        samples[a] = tone(offsets[i] + a - starts[i], length) if length else tone(silence_offset, 1)
    image[:12 * count] = b"".join(headers)
    return Bank(bytes(image), waves, samples, lengths, starts)


@lru_cache(maxsize=8192)
def pitch(rate):
    """Return FN and signed octave; FN=0,OCT=1 advances once per 44100 Hz tick."""
    octave = max(-7, min(7, math.floor(math.log2(rate / RATE)) + 1))
    fn = round(1024 * (rate / (RATE * 2 ** (octave - 1)) - 1))
    if fn >= 1024 and octave < 7:
        return 0, octave + 1
    return min(1023, max(0, fn)), octave


def volume(nibble, gain):
    # TL is in 0.375 dB steps. Bit 0 selects an immediate volume change.
    if not nibble:
        return 0xff
    tl = round(-20 * math.log10(gain * nibble / 15) / 0.375)
    return min(126, max(0, tl)) * 2 + 1


class Registers:
    def __init__(self):
        self.last = {}
        self.out = []

    def put(self, time, port, reg, value, force=False):
        if force or self.last.get((port, reg)) != value:
            self.out.append((time, port, reg, value))
            self.last[port, reg] = value

    def wave(self, t, reg, v, force=False):
        self.put(t, 2, reg, v, force)

    def set_pitch(self, t, ch, rate):
        fn, oct_ = pitch(rate)
        self.wave(t, 0x20 + ch, ((fn & 127) << 1) | 1)
        self.wave(t, 0x38 + ch, ((oct_ & 15) << 4) | (fn >> 7))

    def start(self, t, ch, tone, rate, level):
        self.wave(t, 0x68 + ch, 0)
        self.set_pitch(t, ch, rate)
        self.wave(t, 0x08 + ch, tone & 255, True)
        self.wave(t, 0x50 + ch, level)
        self.wave(t, 0x68 + ch, 0x80)

    def stop(self, t, ch):
        self.wave(t, 0x50 + ch, 0xff)
        self.wave(t, 0x68 + ch, 0)


class SCC:
    def __init__(self, writer, bank):
        self.writer, self.bank = writer, bank
        self.regs = bytearray(144)
        self.active = [None] * 5

    def write(self, t, r, v):
        if r < 128:
            self.regs[r] = v
            return
        if r >= len(self.regs):
            if v:
                raise ValueError(f"Deformación SCC no soportada: {r:02x}={v:02x}")
            return
        if self.regs[r] == v:
            return
        self.regs[r] = v
        if r < 0x8a:
            channels = [(r - 0x80) // 2]
        elif r < 0x8f:
            channels = [r - 0x8a]
        else:
            channels = range(5)
        for ch in channels:
            period = self.regs[128 + 2*ch] | ((self.regs[129 + 2*ch] & 15) << 8)
            if not (self.regs[143] >> ch & 1) or period <= 8:
                if self.active[ch] is not None:
                    self.writer.stop(t, ch)
                    self.active[ch] = None
                continue
            a = 32 * min(3, ch)
            tone = self.bank.waves[bytes(self.regs[a:a+32])]
            sample_rate = ARCADE_CLOCK / (1 + period)
            level = volume(self.regs[138 + ch] & 15, SCC_GAIN)
            if tone != self.active[ch]:
                self.writer.start(t, ch, tone, sample_rate, level)
                self.active[ch] = tone
            else:
                self.writer.set_pitch(t, ch, sample_rate)
                self.writer.wave(t, 0x50 + ch, level)


class PCMVoice:
    """Follow the source cursor when the driver bends a sample or changes its loop bit."""
    def __init__(self, writer, slot):
        self.writer, self.slot = writer, slot
        self.length = 0
        self.loop = False
        self.rate = ARCADE_CLOCK / (4 * 4096)
        self.pos = self.time = 0

    def advance(self, t):
        if self.length:
            pos = self.pos + (t - self.time) * self.rate / RATE
            if pos >= self.length:
                if self.loop:
                    pos %= self.length
                else:
                    end = self.time + math.ceil((self.length - self.pos) * RATE / self.rate)
                    self.writer.stop(min(end, t), self.slot)
                    self.length = 0
            self.pos = pos
        self.time = t


def convert(events, bank):
    """Yield chronological (44100-Hz time, OPL4 port, register, data) tuples.

    The hardware initializer is INIT. Retain earlier bus writes (especially wave RAM)
    when seeking into a cue; crop the output afterwards if a capture starts at boot.
    """
    w = Registers()
    scc = SCC(w, bank)
    pcm = bytearray(14)
    pcm[12] = 0xff
    voices = [PCMVoice(w, 5), PCMVoice(w, 6)]
    fm = bytearray(256)
    banks = 0
    last_t = 0
    for t, k, r, v in events:
        if t < last_t:
            raise ValueError(f"Captura de audio fuera de orden ({t} después de {last_t})")
        if t != last_t:
            for voice in voices:
                voice.advance(t)
        last_t = t
        if k == 0:
            fm[r] = v
            if r in (2, 3, 4):
                continue
            if 0xa0 <= r <= 0xa8 or 0xb0 <= r <= 0xb8:
                ch = r & 15
                hi = fm[0xb0 + ch]
                block = (hi >> 2) & 7
                fn = fm[0xa0 + ch] | (hi & 3) << 8
                # The FM part of the MoonSound runs at clock / 684 (arcade / 72).
                fn = round(fn * (ARCADE_CLOCK / 72) / (OPL4_CLOCK / 684))
                if fn >= 1024 and block < 7:
                    fn, block = round(fn/2), block+1
                fn = min(1023, fn)
                w.put(t, 0, 0xa0 + ch, fn & 255)
                w.put(t, 0, 0xb0 + ch, (hi & 0x20) | (block << 2) | (fn >> 8))
            elif 0xc0 <= r <= 0xc8:
                w.put(t, 0, r, (v & 15) | 0x30)
            elif r >= 0xe0:
                w.put(t, 0, r, (v & 3) if fm[1] & 32 else 0)
            elif r != 1:
                w.put(t, 0, r, v)
        elif k == 1:
            scc.write(t, r, v)
        elif k == 4:
            banks = v
        elif k in (2, 3):
            if k == 2:
                pcm[r] = v
            if r == 12:
                for ch, voice in enumerate(voices):
                    if voice.length:
                        nib = v >> 4 if ch == 0 else v & 15
                        w.wave(t, 0x50 + voice.slot, volume(nib, PCM_GAIN))
            elif r == 13:
                for ch, voice in enumerate(voices):
                    voice.loop = bool(v & (1 << ch))
            else:
                ch = int(r >= 6)
                voice = voices[ch]
                i = 6 * ch
                if r - i in (0, 1):
                    step = pcm[i] | ((pcm[i+1] & 15) << 8)
                    voice.rate = ARCADE_CLOCK / (4 * (4096 - step))
                    if voice.length:
                        w.set_pitch(t, voice.slot, voice.rate)
                elif r - i == 5:
                    addr = pcm_address(pcm, banks, ch)
                    voice.length = bank.lengths[addr]
                    voice.pos = 0
                    if voice.length:
                        nib = pcm[12] >> 4 if ch == 0 else pcm[12] & 15
                        w.start(t, voice.slot, bank.samples[addr], voice.rate, volume(nib, PCM_GAIN))
                    else:
                        w.stop(t, voice.slot)
        if w.out:
            # Both PCM envelopes can end between these two consecutive bus accesses.
            yield from sorted(w.out, key=lambda row: row[0])
            w.out.clear()
    for voice in voices:
        if voice.length and not voice.loop:
            end = voice.time + math.ceil((voice.length - voice.pos) * RATE / voice.rate)
            w.stop(end, voice.slot)
    yield from sorted(w.out, key=lambda row: row[0])


def write_vgm(path, writes, bank, duration, title="", loop=None):
    if duration < 0 or (loop is not None and not 0 <= loop < duration):
        raise ValueError("Duración o bucle VGM no válido")
    # VGM 87h addresses are relative to the external RAM (MoonSound bus $200000).
    body = bytearray(b"\x67\x66\x87" + struct.pack("<III", len(bank.image)+8, len(bank.image), 0))
    body.extend(bank.image)
    for port, reg, val in INIT:
        body.extend((0xd0, port, reg, val))
    now = 0
    loop_ptr = None

    def wait(t):
        nonlocal now
        if t < now:
            raise ValueError("Escrituras VGM fuera de orden")
        while now < t:
            n = min(65535, t-now)
            if n <= 16:
                body.append(0x70 + n-1)
            else:
                body.extend(struct.pack("<BH", 0x61, n))
            now += n

    def reach(t):
        nonlocal loop_ptr
        if loop is not None and loop_ptr is None and t >= loop:
            wait(loop)
            loop_ptr = len(body)
        wait(t)

    for t, port, reg, val in writes:
        if t > duration:
            break
        reach(t)
        body.extend((0xd0, port, reg, val))
    reach(duration)
    body.append(0x66)
    gd3_fields = (title, "", "City Bomber", "", "MSX / MoonSound", "", "Konami", "",
                  "1987", "", "Converted from the City Bomber (World) sound-bus capture.")
    gd3_text = ("\0".join(gd3_fields) + "\0").encode("utf-16le")
    gd3 = b"Gd3 " + struct.pack("<II", 0x100, len(gd3_text)) + gd3_text
    h = bytearray(256)
    h[:4] = b"Vgm "
    fields = {4: len(h) + len(body) + len(gd3) - 4, 8: 0x171,
              0x14: len(h) + len(body) - 0x14, 0x18: duration,
              0x34: len(h) - 0x34, 0x60: OPL4_CLOCK}
    if loop is not None:
        fields.update({0x1c: len(h) + loop_ptr - 0x1c, 0x20: duration-loop})
    for offset, val in fields.items():
        struct.pack_into("<I", h, offset, val)
    with Path(path).open("wb") as f:
        if Path(path).suffix.lower() == ".vgz":
            with gzip.GzipFile(fileobj=f, filename="", mode="wb", mtime=0) as out:
                out.writelines((h, body, gd3))
        else:
            f.writelines((h, body, gd3))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--rom", type=Path, default=Path(__file__).resolve().parents[2] / "original/citybomb.zip")
    args = parser.parse_args()
    with zipfile.ZipFile(args.rom) as archive:
        source = archive.read("787-e01.1k")
    bank = build_bank(source, [read_events(args.capture)])
    duration, kind = 0, None
    for duration, kind, _, _ in read_events(args.capture):
        pass
    if kind != 7:
        parser.error("La traza no contiene la marca final de MAME")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    write_vgm(args.output, convert(read_events(args.capture), bank), bank, duration, args.output.stem)
    print(f"{duration / RATE:.2f} s, {len(bank.pcm_starts)} muestras, "
          f"{len(bank.waves)} ondas SCC, {len(bank.image)} bytes de SRAM")
