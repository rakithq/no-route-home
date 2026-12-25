#!/usr/bin/env python3
"""Draws the city behind the shell: assets/ui/city.png.

The city is invented: it is not the map of a real place. The streets are a grid
that is turned a little, with a river, an avenue across the grid, and a lake in
the east. The picture is the same each time.

  python3 scripts/draw-city.py            draws the picture again
  python3 scripts/draw-city.py --check    compares the picture with the script

Exit status: 0 when all is good, 1 when the picture is not the one of this
script, 2 on a usage error.

Needs only Python 3.9 or newer. It takes some seconds.
"""

import math
import random
import struct
import sys
import zlib
from array import array
from pathlib import Path

PICTURE = Path(__file__).resolve().parent.parent / "assets" / "ui" / "city.png"

# The places below are in the units of the style sheet: 16 units are 1rem, so the
# picture is 100rem wide and 56.25rem high.
WIDTH = 1600
HEIGHT = 900
# Pixels for one unit: the picture is sharp in a window of 1920x1080.
SCALE = 1.2
PIXELS_X = round(WIDTH * SCALE)
PIXELS_Y = round(HEIGHT * SCALE)

GROUND = (26, 18, 27)
RIVER = (12, 21, 32)
LAKE = (11, 19, 29)
STREET = (255, 160, 76)
GLOW = (255, 132, 40)
WARM_WINDOW = (255, 190, 110)
COLD_WINDOW = (190, 225, 255)

# The grid: a column is 60 units wide and a row is 45 units high. Each fifth
# street is a main street. The places of the computers in the missions, src/screen/route.cpp
# and assets/ui/shell.css use the same numbers.
ANGLE = math.radians(-3.5)
COLUMN = 60
ROW = 45
COLUMNS = range(-2, 29)
ROWS = range(-2, 24)
MAIN = 5


def river_at(y):
    """The middle of the river."""
    return 1004 + 27 * math.sin(y / 128 + 0.6) + 9 * math.sin(y / 49)


def shore_at(y):
    """The west side of the lake. All that is east of it is water."""
    return 1476 + 30 * math.sin(y / 141 + 3.5) + 17 * math.sin(y / 61 + 1.1)


def avenue_at(y):
    """The avenue that goes across the grid."""
    return 640 + 0.83 * y - 60 * math.sin(y / 290)


class Picture:
    """The pixels, and shapes with smooth edges."""

    def __init__(self, color):
        self.values = array("f", color * (PIXELS_X * PIXELS_Y))

    def mix(self, x, y, color, amount):
        place = (y * PIXELS_X + x) * 3
        values = self.values
        for channel in (0, 1, 2):
            old = values[place + channel]
            values[place + channel] = old + (color[channel] - old) * amount

    def box(self, left, top, right, bottom, color, amount):
        """A box in the units of the grid. It stops at the lake."""
        cos, sin = math.cos(ANGLE), math.sin(ANGLE)
        left, top, right, bottom = (side * SCALE for side in (left, top, right, bottom))
        corners = [u * sin + v * cos for u in (left, right) for v in (top, bottom)]
        first = max(0, math.floor(min(corners)) - 1)
        last = min(PIXELS_Y, math.ceil(max(corners)) + 1)
        for y in range(first, last):
            middle = y + 0.5
            # The part of this row that is in the box: u = x cos + y sin, and
            # v = y cos - x sin, where the sine is less than 0.
            start = max((left - 1 - middle * sin) / cos, (top - 1 - middle * cos) / -sin)
            end = min((right + 1 - middle * sin) / cos, (bottom + 1 - middle * cos) / -sin)
            end = min(end, shore_at(middle / SCALE) * SCALE)
            for x in range(max(0, math.floor(start)), min(PIXELS_X, math.ceil(end))):
                u = (x + 0.5) * cos + middle * sin
                v = middle * cos - (x + 0.5) * sin
                inside_x = min(u - left, right - u) + 0.5
                inside_y = min(v - top, bottom - v) + 0.5
                if inside_x > 0 and inside_y > 0:
                    self.mix(x, y, color, amount * min(inside_x, 1) * min(inside_y, 1))

    def band(self, middle_at, width, color, amount):
        """A band from the top to the bottom, for example a river."""
        for y in range(PIXELS_Y):
            unit = (y + 0.5) / SCALE
            middle = middle_at(unit) * SCALE
            slope = middle_at(unit + 0.5) - middle_at(unit - 0.5)
            # The distance to the band is shorter than the distance in the row.
            across = 1 / math.hypot(1, slope)
            half = width / 2 * SCALE
            reach = (half + 1) / across
            for x in range(max(0, math.floor(middle - reach)),
                           min(PIXELS_X, math.ceil(middle + reach))):
                inside = half - abs(x + 0.5 - middle) * across + 0.5
                if inside > 0:
                    self.mix(x, y, color, amount * min(inside, 1))

    def lake(self):
        for y in range(PIXELS_Y):
            shore = shore_at((y + 0.5) / SCALE) * SCALE
            for x in range(max(0, math.floor(shore)), PIXELS_X):
                self.mix(x, y, LAKE, min(x + 1 - shore, 1))

    def rows(self):
        """The rows of a PNG file. Each one starts with 0: it has no filter."""
        size = PIXELS_X * 3
        for y in range(PIXELS_Y):
            row = self.values[y * size:(y + 1) * size]
            yield b"\0" + bytes(int(value + 0.5) for value in row)


def draw_blocks(picture, chance):
    """The houses, with light in some windows."""
    for column in COLUMNS:
        for row in ROWS:
            # A dark yard in some places, so that the grid is not too regular.
            yard = chance.random() < 0.05
            left = column * COLUMN + 5
            end = (column + 1) * COLUMN - 5
            while left < end - 4:
                width = 8 + 15 * chance.random()
                right = min(left + width, end)
                for top in (row * ROW + 5, row * ROW + 23.5):
                    light = chance.random()
                    lit = chance.random() < 0.32
                    warm = chance.random() < 0.8
                    x = left + 2 + 4 * chance.random()
                    y = top + 3 + 8 * chance.random()
                    if yard:
                        continue
                    color = (33 + 21 * light, 23 + 13 * light, 33 + 12 * light)
                    picture.box(left, top, right - 1.5, top + 15.5, color, 1)
                    if lit and x + 2.2 < right - 1.5:
                        window, amount = (WARM_WINDOW, 0.75) if warm else (COLD_WINDOW, 0.6)
                        picture.box(x, y, x + 2.2, y + 2.2, window, amount)
                left = right


def draw_streets(picture, main):
    """The small streets, or the main streets with their light."""
    width, amount = (3.4, 0.75) if main else (1.1, 0.3)
    glow, glow_amount = (14, 0.17) if main else (5, 0.07)
    first_x, last_x = COLUMNS[0] * COLUMN, COLUMNS[-1] * COLUMN
    first_y, last_y = ROWS[0] * ROW, ROWS[-1] * ROW
    for size, color, strength in ((glow, GLOW, glow_amount), (width, STREET, amount)):
        for column in COLUMNS:
            if (column % MAIN == 0) == main:
                x = column * COLUMN
                picture.box(x - size / 2, first_y, x + size / 2, last_y, color, strength)
        for row in ROWS:
            if (row % MAIN == 0) == main:
                y = row * ROW
                picture.box(first_x, y - size / 2, last_x, y + size / 2, color, strength)


def draw_city():
    picture = Picture(GROUND)
    draw_blocks(picture, random.Random(2005))
    draw_streets(picture, main=False)
    picture.band(river_at, 32, RIVER, 1)
    # The main streets and the avenue cross the river on bridges.
    draw_streets(picture, main=True)
    picture.band(avenue_at, 18, GLOW, 0.18)
    picture.band(avenue_at, 4.2, STREET, 0.85)
    picture.lake()
    picture.band(lambda y: shore_at(y) - 9, 3, STREET, 0.8)
    return b"".join(picture.rows())


def chunk(name, data):
    return struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))


def png(rows):
    """Only the three parts that a PNG file must have: no text, no date, no author."""
    header = struct.pack(">IIBBBBB", PIXELS_X, PIXELS_Y, 8, 2, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) +
            chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def is_same(file, rows):
    """Compares the pixels and not the bytes: zlib is not the same everywhere."""
    empty = png(b"")
    header_end = 8 + 25
    if file[:header_end] != empty[:header_end]:
        return False
    size = struct.unpack(">I", file[header_end:header_end + 4])[0]
    data = file[header_end + 8:header_end + 8 + size]
    if file != empty[:header_end] + chunk(b"IDAT", data) + chunk(b"IEND", b""):
        return False
    old = zlib.decompress(data)
    # The sine of another system can be a little different in its last digit.
    return len(old) == len(rows) and all(abs(a - b) <= 2 for a, b in zip(old, rows))


def main(arguments):
    if arguments not in ([], ["--check"]):
        print(__doc__, file=sys.stderr)
        return 2
    rows = draw_city()
    if not arguments:
        PICTURE.write_bytes(png(rows))
        return 0
    if is_same(PICTURE.read_bytes(), rows):
        print("draw-city: the picture is the one of this script")
        return 0
    print("draw-city: the picture is different, run scripts/draw-city.py", file=sys.stderr)
    return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
