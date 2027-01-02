#!/usr/bin/env python3
"""The palettes of the game as JASC-PAL files, which most paint programs open and save, and back.

    python3 tools/palettes.py encode data/maps/palettes/NAME.pal build/assets/maps/palettes/NAME.palette

A color has 5 bits each of red, green and blue in the ROM. In the file they are 0 to 255, with the high bits repeated below,
so that black is 0 and white 255. On the way back only the high 5 bits count, and any color is fine."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pack  # noqa: E402

HEADER = ["JASC-PAL", "0100"]


def rgb(palette):
    """The (red, green, blue), 0 to 255, of the colors of a palette in the ROM."""
    colors = [int.from_bytes(palette[i:i + 2], "little") for i in range(0, len(palette), 2)]
    return [tuple((color >> shift & 31) << 3 | (color >> shift & 31) >> 2 for shift in (0, 5, 10)) for color in colors]


def decode(palette):
    """The text of the file for a palette of the ROM."""
    if len(palette) % 2 or any(byte & 0x80 for byte in palette[1::2]):
        raise ValueError("not a palette")
    colors = rgb(palette)
    return "\n".join(HEADER + [str(len(colors))] + [f"{red} {green} {blue}" for red, green, blue in colors]) + "\n"


def encode(text):
    """The palette for the text of a file."""
    lines = [line.split() for line in text.split("\n") if line.strip()]
    if [" ".join(line) for line in lines[:2]] != HEADER:
        raise ValueError("not a JASC-PAL file")
    colors = [[int(number) for number in line[:3]] for line in lines[3:]]  # some programs write a fourth number, the opacity
    if len(colors) != int(lines[2][0]):
        raise ValueError(f"{len(colors)} colors, but the third line says {lines[2][0]}")
    if any(len(color) != 3 or not all(0 <= part <= 255 for part in color) for color in colors):
        raise ValueError("a color is three numbers from 0 to 255")
    return b"".join((red >> 3 | green >> 3 << 5 | blue >> 3 << 10).to_bytes(2, "little") for red, green, blue in colors)


def encode_file(source, out):
    with open(source, encoding="ascii") as f:
        try:
            palette = encode(f.read())
        except (ValueError, IndexError) as e:
            sys.exit(f"{source}: {e}")
    with open(out, "wb") as f:
        f.write(pack.pack_for(out, palette))


if __name__ == "__main__":
    if len(sys.argv) != 4 or sys.argv[1] != "encode":
        sys.exit(__doc__)
    encode_file(*sys.argv[2:])
