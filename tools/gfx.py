#!/usr/bin/env python3
"""The tiles of the game as pictures to see and change (data/**/*.png), and back.

    python3 tools/gfx.py encode data/graphics/field_obj_tiles/NAME.png build/assets/graphics/field_obj_tiles/NAME.4bpp.packed

The name of the output says how many bits a pixel has in the ROM (.4bpp or .8bpp) and whether and how it is packed
(tools/pack.py).

A file is an indexed PNG with 16 tiles of 8x8 pixels in a row, or fewer if there are fewer. Only the numbers of its colors
count, not the colors: these show what the tiles look like in the game (tools/tile_colors.py), and are in the palettes of
their own (data/**/*.pal). Keep the file indexed, and its colors in their order.

A tile of 4 bits has 16 colors and the game says for each place with which palette it is drawn. If a picture needs several,
its PNG has them one after the other, 16 colors each, and only the low 4 bits of a pixel count: a tile drawn with another
palette than before is the same tile. Color 255 stands for no tile at all, in the last row behind the last one."""
import os
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pack  # noqa: E402

SIGNATURE = b"\x89PNG\r\n\x1a\n"
HEADER = struct.Struct(">2I5B")     # width, height, depth, color type, compression, filter, interlace
GRAY, TRUE_COLOR, INDEXED = 0, 2, 3
TILES_PER_ROW = 16
NO_TILE = 255
GRAYS = [(i * 17, i * 17, i * 17) for i in range(16)]
# The passes of an interlaced PNG: the first column and row, and the distance to the next
PASSES = [(0, 0, 8, 8), (4, 0, 8, 8), (0, 4, 4, 8), (2, 0, 4, 4), (0, 2, 2, 4), (1, 0, 2, 2), (0, 1, 1, 2)]


# ---- PNG files

def write_png(width, rows, colors, transparent=None):
    """An indexed PNG of the rows (bytes, a pixel each) with these colors, one of which can be transparent."""
    depth = 4 if len(colors) <= 16 else 8
    if depth == 4:
        rows = [bytes(a << 4 | b for a, b in zip(row[::2], row[1::2] + bytes(1))) for row in rows]
    chunks = [(b"IHDR", HEADER.pack(width, len(rows), depth, INDEXED, 0, 0, 0)), (b"PLTE", bytes(part for color in colors for part in color))]
    if transparent is not None:
        chunks.append((b"tRNS", b"\xFF" * transparent + b"\0"))
    return png_file(chunks, rows)


def write_rgb_png(width, rows):
    """A PNG without a palette: rows of three bytes for each pixel."""
    return png_file([(b"IHDR", HEADER.pack(width, len(rows), 8, TRUE_COLOR, 0, 0, 0))], rows)


def png_file(chunks, rows):
    chunks = [*chunks, (b"IDAT", zlib.compress(b"".join(b"\0" + row for row in rows), 9)), (b"IEND", b"")]
    return SIGNATURE + b"".join(struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data)) for name, data in chunks)


def unfilter(kind, line, above):
    """Undoes the filter of a row in place. A pixel is a byte at most, so the one to the left is the byte to the left."""
    if kind == 1:
        for i in range(1, len(line)):
            line[i] = line[i] + line[i - 1] & 0xFF
    elif kind == 2:
        for i, up in enumerate(above):
            line[i] = line[i] + up & 0xFF
    elif kind == 3:
        for i, up in enumerate(above):
            line[i] = line[i] + ((line[i - 1] if i else 0) + up) // 2 & 0xFF
    elif kind == 4:
        for i, up in enumerate(above):
            left, corner = (line[i - 1], above[i - 1]) if i else (0, 0)
            a, b, c = abs(up - corner), abs(left - corner), abs(left + up - 2 * corner)
            line[i] = line[i] + (left if a <= b and a <= c else up if b <= c else corner) & 0xFF
    elif kind:
        raise ValueError("unknown filter in the PNG")


def read_rows(data, width, height, depth):
    """Reads (rows of pixels, the rest of the data) of a picture, or of one pass of it."""
    length = (width * depth + 7) // 8
    above, rows = bytes(length), []
    for start in range(0, height * (length + 1), length + 1):
        line = bytearray(data[start + 1:start + 1 + length])
        if len(line) != length:
            raise ValueError("the PNG is cut off")
        unfilter(data[start], line, above)
        above = line
        if depth < 8:
            line = [byte >> shift & (1 << depth) - 1 for byte in line for shift in range(8 - depth, -1, -depth)]
        rows.append(bytes(line[:width]))
    return rows, data[height * (length + 1):]


def read_png(png):
    """(width, rows, colors) of an indexed PNG, or one with up to 16 grays and no palette, whose numbers are then the colors'."""
    if png[:8] != SIGNATURE:
        raise ValueError("not a PNG file")
    chunks, pos = {}, 8
    while pos + 8 <= len(png):
        size, name = struct.unpack_from(">I4s", png, pos)
        chunks[name] = chunks.get(name, b"") + png[pos + 8:pos + 8 + size]
        pos += 12 + size
    width, height, depth, kind, _, _, interlaced = HEADER.unpack(chunks[b"IHDR"])
    if kind != INDEXED and (kind != GRAY or depth > 4):
        raise ValueError("save it as an indexed PNG, with the colors in the order they had")
    data = zlib.decompress(chunks[b"IDAT"])
    if interlaced:
        rows = [bytearray(width) for _ in range(height)]
        for left, top, right, down in PASSES:
            columns, lines = len(range(left, width, right)), len(range(top, height, down))
            if columns:
                part, data = read_rows(data, columns, lines, depth)
                for y, row in zip(range(top, height, down), part):
                    rows[y][left::right] = row
        rows = [bytes(row) for row in rows]
    else:
        rows, _ = read_rows(data, width, height, depth)
    palette = chunks.get(b"PLTE", b"")
    return width, rows, [tuple(palette[i:i + 3]) for i in range(0, len(palette), 3)]


# ---- tiles

def split_tiles(data, bits):
    """The tiles of the ROM as 64 pixels each."""
    if bits == 4:
        data = bytes(part for byte in data for part in (byte & 15, byte >> 4))
    return [data[i:i + 64] for i in range(0, len(data), 64)]


def decode(data, bits, colors=None, banks=None):
    """The PNG for tiles of the ROM: `colors` are those of one or more palettes, `banks` says with which of them each
    tile is drawn."""
    tiles = split_tiles(data, bits)
    if not tiles or len(data) % (8 * bits):
        raise ValueError("not a number of whole tiles")
    colors, columns = list(colors or GRAYS), min(TILES_PER_ROW, len(tiles))
    if bits == 4:                   # only the palettes that are in use
        banks = banks or [0] * len(tiles)
        used = sorted(set(banks))
        colors = [color for bank in used for color in colors[16 * bank:16 * bank + 16]]
        tiles = [bytes(pixel | used.index(bank) << 4 for pixel in tile) for tile, bank in zip(tiles, banks)]
    missing = -len(tiles) % columns
    if missing and (bits == 8 or len(colors) > NO_TILE):    # no color is free for the places without a tile: a row that the tiles fill
        columns, missing = next(n for n in range(columns, 0, -1) if len(tiles) % n == 0), 0
    if missing:
        tiles += [bytes([NO_TILE]) * 64] * missing
        colors += [(0, 0, 0)] * (NO_TILE + 1 - len(colors))
    rows = [b"".join(tile[y:y + 8] for tile in tiles[first:first + columns])
            for first in range(0, len(tiles), columns) for y in range(0, 64, 8)]
    return write_png(8 * columns, rows, colors, NO_TILE if missing else None)


def encode(png, bits):
    """The tiles of a PNG as they are in the ROM."""
    width, rows, _ = read_png(png)
    if not width or not rows or width % 8 or len(rows) % 8:
        raise ValueError(f"{width}x{len(rows)} pixels are not whole tiles of 8x8")
    tiles = [b"".join(row[x:x + 8] for row in rows[y:y + 8]) for y in range(0, len(rows), 8) for x in range(0, width, 8)]
    if bits == 8:
        return b"".join(tiles)
    while tiles and tiles[-1] == bytes([NO_TILE]) * 64:
        tiles.pop()
    if any(NO_TILE in tile for tile in tiles):
        raise ValueError(f"color {NO_TILE} is for the places behind the last tile")
    pixels = b"".join(tiles)
    return bytes(a & 15 | (b & 15) << 4 for a, b in zip(pixels[::2], pixels[1::2]))


def bits_of(path):
    """How many bits a pixel has in the file of this name: NAME.4bpp, NAME.8bpp.packed ..."""
    return 8 if ".8bpp" in os.path.basename(path) else 4


def encode_file(source, out):
    with open(source, "rb") as f:
        try:
            tiles = encode(f.read(), bits_of(out))
        except (ValueError, KeyError, struct.error, zlib.error) as e:
            sys.exit(f"{source}: {e}")
    with open(out, "wb") as f:
        f.write(pack.pack_for(out, tiles))


if __name__ == "__main__":
    if len(sys.argv) != 4 or sys.argv[1] != "encode":
        sys.exit(__doc__)
    encode_file(*sys.argv[2:])
