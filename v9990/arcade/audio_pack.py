"""Place the shared MoonSound SRAM image and standard VGM commands in ASCII16 banks."""
import json
import struct
import zlib


# Concurrent streams must never change one another's tone, pitch, level or gate.
# Slots 0..1: SCC effects, 2..5: music, 6: PCM B, 7: player wreck.
SLOT_LANES = (3, 3, 0, 0, 0, 0, 2, 4)


def prepare_wave_writes(stream, code, cue):
    """Route cartridge voices in-place, preserving VGM timing and loop pointers."""
    offset = cue["offset"]
    end = offset + cue["size"]
    while offset < end:
        opcode = stream[offset]
        if opcode == 0xD0:
            port, register, value = stream[offset + 1:offset + 4]
            if port == 2 and 0x08 <= register < 0xF8:
                # The arcade's PCM A carries both drums and the wreck. The
                # isolated VGMs each assume exclusive use of its registers.
                slot = (register - 8) % 24
                if code == "37" and slot == 5:
                    slot = 7
                    stream[offset + 2] = register + 2
                    if register == 0x55 and value != 0xFF:
                        # The wreck now overlaps the drums. Trim it by 3 dB
                        # (eight TL steps), preserving direct load and silence.
                        stream[offset + 3] = min(127, (value >> 1) + 8) * 2 + (value & 1)
                # 5C is the entire opening mix and plays alone.
                if slot >= len(SLOT_LANES) or (code != "5c" and SLOT_LANES[slot] != cue["lane"]):
                    raise ValueError(f"VGM {code} cannot use OPL4 slot {slot} on lane {cue['lane']}")
            if code == "73" and port == 2 and register in (0x50, 0x51) and value != 0xFF:
                # Raise the basic shot 7.5 dB. Keep the direct-load bit.
                level = max(0, (value >> 1) - 20)
                stream[offset + 3] = (level << 1) | (value & 1)
            offset += 4
        elif opcode == 0x61:
            offset += 3
        elif opcode == 0x66:
            return
        else:
            raise ValueError(f"Unexpected VGM opcode {opcode:#04x} in cue {code}")
    raise ValueError(f"VGM {code} has no end command")


def pack_audio(resources, place, symbols):
    assets = resources / "audio"
    bank = zlib.decompress((assets / "ondas.zlib").read_bytes())
    stream = bytearray(zlib.decompress((assets / "secuencias.zlib").read_bytes()))
    cues = json.loads((assets / "pistas.json").read_text())["cues"]
    for code, cue in cues.items():
        prepare_wave_writes(stream, code, cue)
    place("AudioWaves", bank, True)
    base, _ = place("AudioStreams", stream, True, descriptors=False)
    def pointer(pos):
        return struct.pack("<BH", base+pos//16384, 32768+pos%16384)
    # Keep the directory outside the fixed 16 KiB gameplay bank. Each entry
    # selects a command start and an optional loop point across the data banks.
    table = bytearray()
    for i in range(0x7c):
        cue = cues.get(f"{i:02x}")
        if not cue:
            table.extend(bytes(6))
            continue
        off = cue['offset']
        table.extend(pointer(off))
        table.extend(bytes(3) if cue['loop'] is None else pointer(off+cue['loop']))
    place("AudioCues", table, True, descriptors=False)
