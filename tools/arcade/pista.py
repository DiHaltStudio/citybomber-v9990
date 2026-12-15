"""World-set course data. Coordinates are in pixels, X across the road, Y along it."""
import struct
from bisect import bisect_right
from zipfile import ZipFile


def program_roms(source):
    with ZipFile(source) as rom:
        def interleave(even, odd):
            a, b = rom.read(even), rom.read(odd)
            result = bytearray(2 * len(a))
            result[::2], result[1::2] = a, b
            return result

        return (interleave("787-g10.15k", "787-g09.15h"),
                interleave("787-g04.13f", "787-g03.13d"))


class Course:
    """Follow the section and metatile pointers read at $C06E / $C1CA."""
    def __init__(self, low, high, stage):
        config, = struct.unpack_from(">I", low, 0xcda2 + 4 * (stage - 1))
        section, self.front, self.back, _ = struct.unpack_from(">4I", low, config)
        self.high = high
        self.urban = stage == 1
        self.sections = []
        while True:
            values = struct.unpack_from(">4HIHI", low, section)
            if values[0] == 0xffff:
                break
            self.sections.append(values)
            section += 18
        self.starts = [entry[0] for entry in self.sections]

    def section(self, y):
        return self.sections[bisect_right(self.starts, y) - 1]

    def cell(self, x, y, front=True):
        """Return the native (collision word, tile word, palette/flip attribute)."""
        start, _, left, stride, names, back_stride, back_names = self.section(y)
        side = 4 if front or not self.urban else 8
        base = self.front if front else self.back
        palette = 16 if front else (48 if self.urban else 32)
        if not front:
            stride, names = back_stride, back_names
        block, within = divmod((x - left) // 8, side)
        if not 0 <= block < stride or y < start:
            return 0, 0, 0
        row, line = divmod((y - start) // 8, side)
        code = self.high[names - 0x180000 + row * stride + block]
        flip = bool(code & 128)
        if flip:
            within = side - 1 - within
        address = base - 0x180000 + 4 * (((code & 127) * side + line) * side + within)
        kind, graphic = struct.unpack_from(">HH", self.high, address)
        attr = palette + (graphic >> 12) + ((graphic & 0x0400) >> 3)
        if flip:
            kind ^= 128
            if not front or (kind & 7) + (attr & 8) != 10:
                kind ^= 0x2000
        mask = 0x03ff if self.urban and not front and not flip else 0x0bff
        tile = 0xe080 + ((graphic & mask) ^ (0x0800 if flip else 0))
        return kind, tile, attr


def urban_buildings(low, high):
    """Absolute (tile row, column) -> (collision, graphic) for type $0B stamps."""
    cells = {}
    # $EE0E selects the two urban object lists. $D0DC stamps four strips
    # of 2x8 characters into the foreground and collision rings.
    for start in struct.unpack_from(">2I", low, 0xee0e):
        for offset in range(start, len(low), 8):
            y, x, kind, style, _ = struct.unpack_from(">HHBBH", low, offset)
            if y == 0xffff:
                break
            if kind != 11:
                continue
            pointer, = struct.unpack_from(">I", high, 0x2e050 + style * 4)
            for strip in range(4):
                for line in range(8):
                    for column in range(2):
                        address = pointer - 0x180000 + strip*64 + line*8 + column*4
                        cells[y//8-line, x//8+2*strip+column] = struct.unpack_from(">HH", high, address)
    return cells
