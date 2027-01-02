#!/usr/bin/env python3
"""Draws sprites as they look in the game: all frames as a PNG, and the animation as a GIF.

    python3 tools/preview_sprite.py --sprite gMarioAnims --gif mario.gif                by the name of its animation set
    python3 tools/preview_sprite.py --bank 3 --index 94 --sheet beanie.png --scale 3    by its place in gSpriteTables
    python3 tools/preview_sprite.py --sprite NAME.sprite.json --tiles NAME.png --palette NAME.pal --gif out.gif
    python3 tools/preview_sprite.py --bank 8 --out sprites/                             each sprite of a bank, or of --all

  --anim N|all      which animation (default: all, in the GIF one after the other)
  --bright          with the palettes for the Game Boy Player (gSpritePalettesBright)
  --scale N         makes each pixel N times as large

With a name or a number, the animations and tiles are those in data/, with your changes, and the palettes those of baserom.gba.
With --sprite FILE it needs no ROM: the tiles can be a .png or .4bpp file, the palette a .pal or .palette file, packed or not.

On the sheet an animation has one or more rows, with a frame next to the other. Of two parts at the same place the first one is
in front. Nothing is blended, and nothing turned or scaled but the parts with a matrix of their own (tools/sprites.py)."""
import argparse
import functools
import math
import os
import struct
import sys
from concurrent.futures import ProcessPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gfx  # noqa: E402
import pack  # noqa: E402
import palettes  # noqa: E402
import sprites  # noqa: E402
import tile_colors  # noqa: E402
from symbols import ROOT, load_programs  # noqa: E402

FRAMES_PER_ROW = 16
GAP = 2                             # pixels between the frames of a sheet
CLEAR = 0                           # the color number of what is transparent
FULL_TURN = 65536
LZW_CODES = 4096                    # a GIF starts over when it has that many


# ---- what there is to draw

class Sprite:
    """A set of animations with its tiles and its colors. `colors` are those of one or more palettes."""

    def __init__(self, name, sprite, tiles, colors):
        self.name, self.cells, self.animations = name, sprite["cells"], sprite["animations"]
        self.bits = 8 if sprite["colors"] == 256 else 4
        self.tiles = gfx.split_tiles(tiles, self.bits)
        self.colors = (colors + [(0, 0, 0)] * 16)[:max(16, min(len(colors), 256))]

    def frames(self, number):
        """(cell, duration in 1/60 s, flipX, flipY) of each frame of an animation."""
        animation, flip_x, flip_y = self.animations[number], False, False
        for _ in self.animations:   # one that is another one mirrored
            if "mirrorOf" not in animation:
                break
            flip_x, flip_y = flip_x ^ animation["flipX"], flip_y ^ animation["flipY"]
            animation = self.animations[animation["mirrorOf"]]
        return [(frame["cell"], frame["duration"], flip_x, flip_y) for frame in animation.get("frames", [])]

    def part_pixels(self, part):
        """The pixels of a part as rows, before it is mirrored or turned."""
        width, height = sprites.size_of(part)
        columns = width // 8
        first = part["tile"] * 4 // self.bits  # counted in units of 32 bytes
        bank = part.get("palette", 0) << 4 if self.bits == 4 else 0
        if bank >= len(self.colors):
            bank = 0
        blank = bytes(64)
        rows = []
        for row in range(height // 8):
            tiles = [self.tiles[n] if n < len(self.tiles) else blank for n in range(first + row * columns, first + (row + 1) * columns)]
            rows += [[pixel and pixel | bank for tile in tiles for pixel in tile[y:y + 8]] for y in range(0, 64, 8)]
        return rows

    def draw_part(self, part, affine):
        """(x, y, rows) of a part on the screen."""
        rows = self.part_pixels(part)
        if "matrix" in part:
            rows = turned(rows, affine[part["matrix"]], part.get("doubleSize", False))
        if part.get("flipX"):
            rows = [row[::-1] for row in rows]
        if part.get("flipY"):
            rows = rows[::-1]
        return part["x"], part["y"], rows

    @functools.lru_cache(maxsize=None)
    def picture(self, number, flip_x, flip_y):
        """The pixels of a cell that are not transparent: (x, y) from the place of the sprite -> color."""
        cell, pixels = self.cells[number], {}
        for part in reversed(cell["parts"]):  # the first one is in front
            left, top, rows = self.draw_part(part, cell.get("affine", []))
            pixels.update({(left + x, top + y): color for y, row in enumerate(rows) for x, color in enumerate(row) if color})
        if flip_x or flip_y:
            pixels = {(-1 - x if flip_x else x, -1 - y if flip_y else y): color for (x, y), color in pixels.items()}
        return pixels


def turned(rows, matrix, double):
    """The rows of a part with a matrix, as the hardware draws it: for each pixel on the screen the nearest one of the part."""
    width, height = len(rows[0]), len(rows)
    box_width, box_height = (2 * width, 2 * height) if double else (width, height)
    if not matrix["scaleX"] or not matrix["scaleY"]:
        return [[CLEAR] * box_width for _ in range(box_height)]
    angle = -2 * math.pi * matrix["rotation"] / FULL_TURN
    sin, cos = math.sin(angle), math.cos(angle)
    a, b, c, d = (int(256 * part) for part in (cos / matrix["scaleX"], -sin / matrix["scaleX"], sin / matrix["scaleY"], cos / matrix["scaleY"]))
    out = []
    for y in range(-box_height // 2, box_height // 2):
        line = []
        for x in range(-box_width // 2, box_width // 2):
            u, v = (a * x + b * y >> 8) + width // 2, (c * x + d * y >> 8) + height // 2
            line.append(rows[v][u] if 0 <= u < width and 0 <= v < height else CLEAR)
        out.append(line)
    return out


# ---- pictures

def frames_of(sprite, numbers):
    """(frames of each animation as (rows, duration), width, height): all pictures have the size of the largest."""
    chosen = [[(sprite.picture(cell, flip_x, flip_y), duration) for cell, duration, flip_x, flip_y in sprite.frames(number)] for number in numbers]
    places = [place for animation in chosen for pixels, _ in animation for place in pixels]
    if not places:
        return None
    left, right = min(x for x, _ in places), max(x for x, _ in places) + 1
    top, bottom = min(y for _, y in places), max(y for _, y in places) + 1

    def rows_of(pixels):
        rows = [bytearray(right - left) for _ in range(bottom - top)]
        for (x, y), color in pixels.items():
            rows[y - top][x - left] = color
        return [bytes(row) for row in rows]

    return [[(rows_of(pixels), duration) for pixels, duration in animation] for animation in chosen], right - left, bottom - top


def enlarged(rows, scale):
    return [bytes(pixel for pixel in row for _ in range(scale)) for row in rows for _ in range(scale)] if scale > 1 else rows


def sheet(animations, width, height):
    """All frames in one picture."""
    lines = [[rows for rows, _ in animation[i:i + FRAMES_PER_ROW]] for animation in animations for i in range(0, len(animation), FRAMES_PER_ROW)]
    columns = max(len(line) for line in lines)
    blank, full = bytes(width), columns * (width + GAP) - GAP
    out = []
    for line in lines:
        if out:
            out += [bytes(full)] * GAP
        line = line + [[blank] * height] * (columns - len(line))
        out += [bytes(GAP).join(rows[y] for rows in line) for y in range(height)]
    return out


def lzw(pixels, bits):
    """The pixels of a picture, packed as in a GIF. They are numbers of `bits` bits."""
    clear = 1 << bits
    out, buffer, filled = bytearray(), 0, 0
    codes, size, prefix = {}, bits + 1, b""

    def write(code):
        nonlocal buffer, filled
        buffer |= code << filled
        filled += size
        while filled >= 8:
            out.append(buffer & 0xFF)
            buffer, filled = buffer >> 8, filled - 8

    write(clear)
    codes = {bytes([n]): n for n in range(clear)}
    count = clear + 2               # clear + 1 is the end
    for pixel in pixels:
        longer = prefix + bytes([pixel])
        if longer in codes:
            prefix = longer
            continue
        write(codes[prefix])
        if count < LZW_CODES:
            codes[longer] = count
            if count == 1 << size:
                size += 1
            count += 1
        else:
            write(clear)
            codes, size, count = {bytes([n]): n for n in range(clear)}, bits + 1, clear + 2
        prefix = longer[-1:]
    write(codes[prefix])
    write(clear + 1)
    if filled:
        out.append(buffer & 0xFF)
    return bytes(out)


def write_gif(width, height, frames, colors):
    """A GIF89a that plays forever, of (rows, duration in 1/60 s)."""
    bits = max(2, (len(colors) - 1).bit_length())
    table = b"".join(bytes(color) for color in colors) + bytes(3 * ((1 << bits) - len(colors)))
    out = [b"GIF89a", struct.pack("<2H3B", width, height, 0x80 | 7 << 4 | bits - 1, CLEAR, 0), table,
           b"\x21\xFF\x0BNETSCAPE2.0\x03\x01\0\0\0"]
    time = shown = 0                # a GIF counts in 1/100 s: what is rounded off goes to the next frame
    for rows, duration in frames:
        time += duration
        delay = max(2, round(time * 100 / 60) - shown)
        shown += delay
        data = lzw(b"".join(rows), bits)
        out.append(struct.pack("<4BH2B", 0x21, 0xF9, 4, 2 << 2 | 1, delay, CLEAR, 0))  # the next frame takes the place of this one
        out.append(struct.pack("<B4HBB", 0x2C, 0, 0, width, height, 0, bits))
        out += [bytes([len(data[i:i + 255])]) + data[i:i + 255] for i in range(0, len(data), 255)] + [b"\0"]
    return b"".join(out) + b"\x3B"


def draw(sprite, anim, scale, sheet_path, gif_path):
    """Writes the files that are asked for. Returns whether there is anything to see, and a line about it."""
    if anim is not None and not 0 <= anim < len(sprite.animations):
        return False, f"{sprite.name} has the animations 0 to {len(sprite.animations) - 1}"
    numbers = range(len(sprite.animations)) if anim is None else [anim]
    found = frames_of(sprite, numbers)
    if not found:
        has_parts = any(sprite.cells[cell]["parts"] for number in numbers for cell, _, _, _ in sprite.frames(number))
        return False, f"{sprite.name}: nothing to draw, it has no {'visible pixels' if has_parts else 'parts'}"
    animations, width, height = found
    animations = [[(enlarged(rows, scale), duration) for rows, duration in animation] for animation in animations]
    frames = [frame for animation in animations for frame in animation]
    if sheet_path:
        rows = sheet(animations, width * scale, height * scale)
        save(sheet_path, gfx.write_png(len(rows[0]), rows, sprite.colors, CLEAR))
    if gif_path:
        save(gif_path, write_gif(width * scale, height * scale, frames, sprite.colors))
    return True, f"{sprite.name}: {len(animations)} animations, {len(frames)} frames of {width}x{height} pixels"


def save(path, data):
    with open(path, "wb") as f:
        f.write(data)


# ---- where the sprites come from

def read(path):
    with open(path, "rb") as f:
        return f.read()


class Game:
    """The sprites of gSpriteTables, from baserom.gba and data/."""

    def __init__(self):
        rom = os.path.join(ROOT, "baserom.gba")
        if not os.path.exists(rom) or not os.path.isdir(os.path.join(ROOT, "data")):
            sys.exit("baserom.gba or data/ is missing: run configure.py first")
        self.program = load_programs()[0]
        self.tables = tile_colors.Tables(self.program, read(rom))

    def name(self, address):
        return self.program.syms[address].name

    def file(self, address, extension):
        """The file in data/ for the symbol that is there."""
        unit = next(unit for start, end, unit, _ in self.program.unit_data if start <= address < end)
        return os.path.join(ROOT, unit, f"{self.name(address)}.{extension}")

    def find(self, name):
        """(bank, number) of the first sprite with this animation set."""
        for bank, entries in enumerate(self.tables.banks):
            for number, entry in enumerate(entries):
                if entry.cells and self.name(entry.cells) == name:
                    return bank, number
        sys.exit(f"{name}: no sprite has an animation set of this name")

    def sprite(self, bank, number, bright):
        if not 0 <= bank < len(self.tables.banks) or not 0 <= number < len(self.tables.banks[bank]):
            sys.exit(f"there is no sprite {number} in bank {bank}")
        entry = self.tables.banks[bank][number]
        palette = self.tables.bytes_from(entry.bright if bright else entry.palette)[:32 * entry.palettes]
        return Sprite(self.name(entry.cells), sprites.load(self.file(entry.cells, "sprite.json")),
                      gfx.encode(read(self.file(entry.tiles, "png")), 4), palettes.rgb(palette))


@functools.cache
def game():
    return Game()


def from_files(path, tiles, palette):
    """A sprite from files of your own."""
    sprite = sprites.load(path)
    bits = 8 if sprite["colors"] == 256 else 4
    data, colors = (pack.unpack(read(file))[0] if os.path.splitext(file)[1] in pack.FORMATS else read(file) for file in (tiles, palette))
    if tiles.endswith(".png"):
        data = gfx.encode(data, bits)
    return Sprite(os.path.basename(path), sprite, data, palettes.rgb(palettes.encode(colors.decode("ascii")) if palette.endswith(".pal") else colors))


def draw_to_folder(job):
    bank, number, args = job
    sprite = game().sprite(bank, number, args.bright)
    path = os.path.join(args.out, f"{bank:02}_{number:03}_{sprite.name}")
    return f"{bank:2} {number:3} " + draw(sprite, args.anim, args.scale, path + ".png", path + ".gif")[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--sprite", help="the name of an animation set, or a .sprite.json file")
    parser.add_argument("--tiles", help="a .png or .4bpp file, with --sprite FILE")
    parser.add_argument("--palette", help="a .pal or .palette file, with --sprite FILE")
    parser.add_argument("--bank", type=int, help="a bank of gSpriteTables")
    parser.add_argument("--index", type=int, help="the number of a sprite in its bank")
    parser.add_argument("--all", action="store_true", help="all sprites of the game, with --out")
    parser.add_argument("--anim", type=lambda text: None if text == "all" else int(text), default=None, metavar="N|all")
    parser.add_argument("--bright", action="store_true", help="the palettes for the Game Boy Player")
    parser.add_argument("--scale", type=int, default=1)
    parser.add_argument("--sheet", metavar="FILE.png")
    parser.add_argument("--gif", metavar="FILE.gif")
    parser.add_argument("--out", metavar="FOLDER", help="for --bank without --index, or --all")
    args = parser.parse_args()
    if args.scale < 1:
        parser.error("--scale is 1 or more")

    if args.all or args.bank is not None and args.index is None:
        if not args.out:
            parser.error("a whole bank needs --out FOLDER")
        banks = game().tables.banks
        if not args.all and not 0 <= args.bank < len(banks):
            parser.error(f"the banks are 0 to {len(banks) - 1}")
        os.makedirs(args.out, exist_ok=True)
        jobs = [(bank, number, args) for bank in (range(len(banks)) if args.all else [args.bank]) for number in range(len(banks[bank]))]
        with ProcessPoolExecutor(int(os.environ.get("PC_CPUS", 0)) or None) as pool:
            for line in pool.map(draw_to_folder, jobs, chunksize=4):
                print(line)
        return

    if not args.sheet and not args.gif:
        parser.error("say what to write: --sheet FILE.png, --gif FILE.gif or both")
    if args.sprite and args.sprite.endswith(".json"):
        if not args.tiles or not args.palette:
            parser.error("--sprite FILE needs --tiles and --palette")
        sprite = from_files(args.sprite, args.tiles, args.palette)
    elif args.sprite:
        sprite = game().sprite(*game().find(args.sprite), args.bright)
    elif args.bank is not None:
        sprite = game().sprite(args.bank, args.index, args.bright)
    else:
        parser.error("say which sprite: --sprite, --bank and --index, or --all")
    print(draw(sprite, args.anim, args.scale, args.sheet, args.gif)[1])


if __name__ == "__main__":
    main()
