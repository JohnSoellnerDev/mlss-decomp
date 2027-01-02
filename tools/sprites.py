#!/usr/bin/env python3
"""The animation sets of the sprites as JSON (data/**/*.sprite.json), and back.

    python3 tools/sprites.py encode data/sprites/field_sprites/NAME.sprite.json build/assets/sprites/field_sprites/NAME.cells ...

An animation set (include/struct/anim_set.h) has the pictures of a sprite, its `cells`, and the `animations` that show them.
The build makes two files of it: NAME.cells, the cells and the tile map, and NAME.anims, the header and the animations. The
second one is where the game's pointers to the set lead. tools/preview_sprite.py draws a set.

  colors        16 or 256
  tileMap       whether the set has a tile map; without one the game makes it (sprite_make_tile_map)
  animations    each has `frames`, a cell and how long it shows (in 1/60 s), or it is another one mirrored (`mirrorOf`,
                `flipX`, `flipY`)
  cells         `format` is how the parts are stored (src/gfx/sprite.cpp, PartFormat0 to PartFormat4): the higher, the smaller
  affine        the matrices of a cell: a rotation (65536 is a full turn) and how large it makes a part (1.0: as it is)
  parts         the OBJs of a cell. `x` and `y` are its upper left corner, seen from the place of the sprite, `tile` is its
                first tile, in units of 32 bytes. What is not there is 0 or false:
    palette     which of the palettes of the sprite (formats 0 to 2)
    priority    which of the priorities of the sprite (0 to 3 in format 0, 0 or 1 in 1 and 3)
    flipX, flipY  mirrored (format 4: only flipX; format 5: neither)
    matrix      the number of its matrix in `affine` (formats 0 and 1). It cannot be mirrored then
    doubleSize  a part with a matrix: it is drawn in a box of twice the size, which begins at `x` and `y`
    blend       blended with what is behind it (format 0)

How many tiles and parts there are, where everything begins, the tiles each cell needs and the tile map come from that."""
import json
import os
import sys

SIZES = ["8x8", "16x16", "32x32", "64x64", "16x8", "32x8", "32x16", "64x32", "8x16", "8x32", "16x32", "32x64"]  # by shape and size
PART_SIZES = [6, 5, 4, 4, 3, 3]
HEADER_SIZE = 8                     # SET_ANIMS
COLORS_256 = 0x80                   # in SET_MAX_PARTS
HAS_TILE_MAP = 1                    # TILE_MAP_FILLED, the first byte of a tile map
MIRRORED, FLIP_X, FLIP_Y = 0x3F, 0x40, 0x80
HAS_AFFINE, COUNT_MASK = 0x80, 0x7F
AFFINE_ON, AFFINE_DOUBLE = 1, 3
MAX_RUN = 128                       # a longer run of tiles is written as 255


def size_of(part):
    """Width and height of a part in pixels."""
    width, height = part["size"].split("x")
    return int(width), int(height)


def signed(number, bits):
    return number - (1 << bits) if number >> bits - 1 else number


# ---- from the ROM

def decode_part(form, data):
    """A part as it is in the file."""
    palette = priority = mode = matrix = flips = blend = 0
    if form == 0:
        y, high0, x, high1, tile, high2 = data
        x, y, tile = signed(x | (high1 & 1) << 8, 9), signed(y, 8), tile | (high2 & 3) << 8
        mode, blend, rest, shape = high0 & 3, high0 >> 2 & 3, high0 & 0x30, high0 >> 6
        matrix, flips, size = high1 >> 1 & 0x1F, high1 >> 4 & 3, high1 >> 6
        priority, palette = high2 >> 2 & 3, high2 >> 4
        unknown = rest or blend > 1 or not mode and matrix & 7
    elif form == 1:
        x, y, low, tile, high = data
        x, y, tile = signed(x, 8), signed(y, 8), tile | (high & 1) << 8
        matrix, flips, palette = low & 0xF, low >> 2 & 3, low >> 4
        priority, mode, size, shape = high >> 1 & 1, high >> 2 & 3, high >> 4 & 3, high >> 6
        unknown = not mode and matrix & 3
    elif form in (2, 3):
        x, y, tile, flags = data
        x, y, flips, size, shape, unknown = signed(x, 8), signed(y, 8), flags >> 2 & 3, flags >> 4 & 3, flags >> 6, 0
        if form == 2:
            palette = flags & 3
        else:
            tile, priority = tile | (flags & 1) << 8, flags >> 1 & 1
    else:
        x, y, tile = data
        shape, size, unknown, x, y = x >> 6, y >> 6, 0, signed(x & 0x3F, 6), signed(y & 0x3F, 6)
        if form == 4:
            tile, flips = tile & 0x7F, tile >> 7
    if unknown or shape == 3 or mode == 2:
        raise ValueError("not a part")
    part = {"x": x, "y": y, "size": SIZES[shape * 4 + size], "tile": tile}
    extras = {"palette": palette, "priority": priority}
    if mode:
        part.update({name: value for name, value in extras.items() if value}, matrix=matrix)
        extras = {"doubleSize": mode == AFFINE_DOUBLE}
    else:
        extras.update(flipX=bool(flips & 1), flipY=bool(flips & 2))
    extras["blend"] = bool(blend)
    return {**part, **{name: value for name, value in extras.items() if value}}


def decode(data):
    """(the animation set at the start of `data`, where its header is, where it ends)"""
    half = lambda place: int.from_bytes(data[place:place + 2], "little")
    cells, pos = [], 1 + 2 * data[0]
    for number in range(data[0]):
        if half(1 + 2 * number) != pos:
            raise ValueError(f"cell {number} is not where it should be")
        cell, count, pos = {}, data[pos], pos + 1
        if count & HAS_AFFINE:
            cell["affine"] = [{"rotation": half(place), "scaleX": signed(half(place + 2), 16) / 256, "scaleY": signed(half(place + 4), 16) / 256}
                              for place in range(pos, pos + 6 * (count & COUNT_MASK), 6)]
            pos += 6 * (count & COUNT_MASK)
            count, pos = data[pos], pos + 1
        form, pos = data[pos], pos + 1
        size = PART_SIZES[form]
        parts = [decode_part(form, data[place:place + size]) for place in range(pos, pos + count * size, size)]
        cells.append({"format": form, **cell, "parts": parts})
        pos += count * size
        pos += 1 + 3 * data[pos]    # the tiles it needs: tile_runs
    size_of_map = tile_map_size(cells)
    header = next((place for place in (pos, pos + size_of_map) if half(place) == place and half(place + 2) == place - pos), None)
    if header is None:
        raise ValueError("no header follows the cells")
    animations, pos = [], header + HEADER_SIZE + 2 * data[header + 7]
    for number in range(data[header + 7]):
        if header + half(header + HEADER_SIZE + 2 * number) != pos:
            raise ValueError(f"animation {number} is not where it should be")
        count, pos = data[pos], pos + 1
        if count:
            animations.append({"frames": [{"cell": data[place], "duration": data[place + 1]} for place in range(pos, pos + 2 * count, 2)]})
            pos += 2 * count
        else:
            mirror, pos = data[pos], pos + 1
            animations.append({"mirrorOf": mirror & MIRRORED, "flipX": bool(mirror & FLIP_X), "flipY": bool(mirror & FLIP_Y)})
    return {"colors": 256 if data[header + 6] & COLORS_256 else 16, "tileMap": bool(half(header + 2)),
            "animations": animations, "cells": cells}, header, pos


def to_text(sprite):
    """The JSON of a set, with a line for each part and a few frames in each."""
    line = lambda value: json.dumps(value)
    out = [f'{{\n  "colors": {sprite["colors"]},\n  "tileMap": {line(sprite["tileMap"])},\n  "animations": [']
    for animation in sprite["animations"]:
        frames = [line(frame) for frame in animation.get("frames", [])]
        rows = [", ".join(frames[i:i + 4]) for i in range(0, len(frames), 4)]
        if len(rows) > 1:
            out.append('    {"frames": [\n      ' + ",\n      ".join(rows) + "\n    ]},")
        else:
            out.append("    " + line(animation) + ",")
    out[-1] = out[-1].rstrip(",")
    out.append('  ],\n  "cells": [')
    for cell in sprite["cells"]:
        head = ", ".join(f'"{name}": {line(cell[name])}' for name in ("format", "affine") if name in cell)
        parts = "\n      " + ",\n      ".join(map(line, cell["parts"])) + "\n    " if cell["parts"] else ""
        out.append(f'    {{{head}, "parts": [{parts}]}},')
    out[-1] = out[-1].rstrip(",")
    return "\n".join(out) + "\n  ]\n}\n"


# ---- what follows from the parts

def tiles_of(part, colors):
    """(first tile, number of tiles) in units of 32 bytes."""
    width, height = size_of(part)
    return part["tile"], width * height // 64 * (2 if colors == 256 else 1)


def tile_runs(cell, colors):
    """The tiles of a cell as [first, number]: in the order of the parts, those that touch put together."""
    runs = []
    for part in cell["parts"]:
        first, count = tiles_of(part, colors)
        start, end, place = first, first + count, len(runs)
        for i, run in enumerate(runs):
            if run[0] <= end and start <= sum(run):
                start, end, place = min(start, run[0]), max(end, sum(run)), i
                runs[i] = None
        runs[place:place + 1] = [[start, end - start]]
        runs = [run for run in runs if run]
    return runs


def parts_per_cell(cells):
    """What the header says: a set without any parts has the highest number."""
    return (max((len(cell["parts"]) for cell in cells), default=0) - 1 & 0x7F) + 1


def tile_map_size(cells):
    return 1 + len(cells) * parts_per_cell(cells)


def tile_map(sprite):
    """Where the tiles of each part are among those of its cell, as sprite_make_tile_map does it."""
    out, stride = bytearray([HAS_TILE_MAP]), parts_per_cell(sprite["cells"])
    for cell in sprite["cells"]:
        row, before, places = bytearray(stride), 0, []
        for first, count in tile_runs(cell, sprite["colors"]):
            places.append((first, count, before))
            before += count
        for i, part in enumerate(cell["parts"]):
            row[i] = next(part["tile"] - first + place for first, count, place in places if first <= part["tile"] < first + count) & 0xFF
        out += row
    return out


# ---- to the ROM

def encode_part(form, part, matrices):
    """The bytes of a part."""
    known = {"x", "y", "size", "tile"} | [{"palette", "priority", "flipX", "flipY", "matrix", "doubleSize", "blend"},
                                          {"palette", "priority", "flipX", "flipY", "matrix", "doubleSize"},
                                          {"palette", "flipX", "flipY"}, {"priority", "flipX", "flipY"}, {"flipX"}, set()][form]
    if wrong := sorted(name for name in set(part) - known if part[name]):
        raise ValueError(f"a part of format {form} has no {wrong[0]}")

    def field(name, limit, least=0):
        if not least <= part.get(name, 0) < limit:
            raise ValueError(f"{name} of a part in format {form} goes from {least} to {limit - 1}, not {part[name]}")
        return part.get(name, 0)

    shape, size = divmod(SIZES.index(part["size"]), 4)
    flips = bool(part.get("flipX")) | bool(part.get("flipY")) << 1
    mode, matrix = 0, 0
    if "matrix" in part:
        mode, matrix = AFFINE_DOUBLE if part.get("doubleSize") else AFFINE_ON, field("matrix", matrices)
        if flips:
            raise ValueError("a part with a matrix cannot be mirrored")
    if form == 0:
        x, y, tile = field("x", 256, -256), field("y", 128, -128), field("tile", 1024)
        return bytes([y & 0xFF, mode | bool(part.get("blend")) << 2 | shape << 6, x & 0xFF, x >> 8 & 1 | matrix << 1 | flips << 4 | size << 6,
                      tile & 0xFF, tile >> 8 | field("priority", 4) << 2 | field("palette", 16) << 4])
    if form in (1, 2, 3):
        place = bytes([field("x", 128, -128) & 0xFF, field("y", 128, -128) & 0xFF])
        tile = field("tile", 256 if form == 2 else 512)
        if form == 1:
            return place + bytes([matrix | flips << 2 | field("palette", 16) << 4, tile & 0xFF,
                                  tile >> 8 | field("priority", 2) << 1 | mode << 2 | size << 4 | shape << 6])
        low = field("palette", 4) if form == 2 else tile >> 8 | field("priority", 2) << 1
        return place + bytes([tile & 0xFF, low | flips << 2 | size << 4 | shape << 6])
    return bytes([field("x", 32, -32) & 0x3F | shape << 6, field("y", 32, -32) & 0x3F | size << 6,
                  field("tile", 128 if form == 4 else 256) | flips << 7])


def encode_cell(cell, colors):
    out, affine = bytearray(), cell.get("affine", [])
    if affine:
        out.append(HAS_AFFINE | len(affine))
        for matrix in affine:
            for number in (matrix["rotation"], round(matrix["scaleX"] * 256), round(matrix["scaleY"] * 256)):
                out += (number & 0xFFFF).to_bytes(2, "little")
    out += bytes([len(cell["parts"]), cell["format"]])
    for part in cell["parts"]:
        out += encode_part(cell["format"], part, len(affine))
    runs = tile_runs(cell, colors)
    out.append(len(runs))
    for first, count in runs:
        out += first.to_bytes(2, "little") + bytes([count if count <= MAX_RUN else 255])
    return out


def with_offsets(pieces, base):
    """The offsets of the pieces, which follow the offsets, and the pieces."""
    offsets, pos = bytearray(), base + 2 * len(pieces)
    for piece in pieces:
        offsets += pos.to_bytes(2, "little")
        pos += len(piece)
    return offsets + b"".join(pieces)


def encode(sprite):
    """The two halves of a set: its cells with the tile map, and its header with the animations."""
    cells, colors = sprite["cells"], sprite["colors"]
    first = bytes([len(cells)]) + with_offsets([encode_cell(cell, colors) for cell in cells], 1)
    map_ = tile_map(sprite) if sprite["tileMap"] else b""
    animations = []
    for animation in sprite["animations"]:
        if "mirrorOf" in animation:
            flips = bool(animation.get("flipX")) * FLIP_X | bool(animation.get("flipY")) * FLIP_Y
            if not flips or not 0 <= animation["mirrorOf"] <= MIRRORED:
                raise ValueError("an animation that is another one mirrored needs flipX or flipY, and the other one's number below 64")
            animations.append(bytes([0, animation["mirrorOf"] | flips]))
        else:
            if any(not 0 <= frame["cell"] < len(cells) for frame in animation["frames"]):
                raise ValueError("a frame shows a cell that is not there")
            animations.append(bytes([len(animation["frames"])]) + b"".join(bytes([frame["cell"], frame["duration"]]) for frame in animation["frames"]))
    tiles = max((sum(tiles_of(part, colors)) for cell in cells for part in cell["parts"]), default=0)
    most = max((sum(count for _, count in tile_runs(cell, colors)) for cell in cells), default=0)
    counts = tiles - 1 & 0x1FF | (min(most - 1, 0x7F) & 0x7F) << 9
    header = b"".join(number.to_bytes(2, "little") for number in (len(first) + len(map_), len(map_), counts))
    header += bytes([parts_per_cell(cells) - 1 | (COLORS_256 if colors == 256 else 0), len(animations)])
    return first + map_, header + with_offsets(animations, HEADER_SIZE)


def load(source):
    with open(source, encoding="utf-8") as f:
        return json.load(f)


def encode_file(source, out):
    """Writes the half of the set that `out` is for."""
    try:
        halves = encode(load(source))
    except (ValueError, KeyError, IndexError, OverflowError) as e:
        sys.exit(f"{source}: {type(e).__name__}: {e}")
    with open(out, "wb") as f:
        f.write(halves[out.endswith(".anims")])


if __name__ == "__main__":
    if len(sys.argv) < 4 or sys.argv[1] != "encode":
        sys.exit(__doc__)
    for path in sys.argv[3:]:
        encode_file(sys.argv[2], path)
