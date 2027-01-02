#!/usr/bin/env python3
"""Draws the map of a room as a PNG: its three layers in the colors of the game, and what lies in the room.

    python3 tools/render_map.py 40 castle_town.png
    python3 tools/render_map.py 24 out.png --objects --zones --blocks --scale 2
    python3 tools/render_map.py --all maps/                          all rooms, maps/room_000.png ...
    python3 tools/render_map.py --list                               the numbers of the rooms and the places they belong to

  --layer N|all     only one layer, in its own size: 0 BG1, 1 BG2, 2 the main one (default: all)
  --collision       the floor of each cell: its height in 8 pixels and a color for it, blue is low and red high. Crossed cells
                    have a block on them, those with a magenta frame are of another kind than usual (MapTile.kind)
  --objects         where the objects are, with their number in the list: characters green, enemies red, others yellow
  --zones           the boxes that start a script, in cyan, with their number
  --blocks          the blocks in orange, and the places with beans in white
  --scale N         makes each pixel N times as large

The files are those in data/, with your changes; which ones a room has, baserom.gba says. Cells, objects, zones and blocks are
where the game shows them: what is higher is further up in the picture, except for walls, which no one can stand on. The map is as it is at first: changes by scripts and animations
are left out, and layers that move at another speed than the camera are where they are with the camera at the upper left."""
import argparse
import functools
import os
import sys
from concurrent.futures import ProcessPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gfx  # noqa: E402
import maps  # noqa: E402
from maps import CELL, LAYERS, MAIN  # noqa: E402

# The digits, 3x5 pixels: the bits of a row each
DIGITS = [(7, 5, 5, 5, 7), (2, 6, 2, 2, 7), (7, 1, 7, 4, 7), (7, 1, 7, 1, 7), (5, 5, 7, 1, 1), (7, 4, 7, 1, 7), (7, 4, 7, 5, 7), (7, 1, 1, 1, 1),
          (7, 5, 7, 5, 7), (7, 5, 7, 1, 7)]
WHITE, BLACK, CYAN, ORANGE, MAGENTA = (255, 255, 255), (0, 0, 0), (0, 255, 255), (255, 150, 0), (255, 0, 255)
OBJECT_COLORS = {1: (80, 255, 80), 3: (255, 60, 60)}  # enum FieldObjType: characters, enemies
OTHER_OBJECT = (255, 255, 0)
BROS = 2                  # the first objects of a room are the bros themselves
HIGHEST_FLOOR = 15
ENDLESS = 0x7F            # RoomZone.height


@functools.lru_cache(None)
def mixed(part, strength):
    """What each value of a channel becomes with so much of this one over it."""
    return bytes(int(old + (part - old) * strength) for old in range(256))


class Canvas:
    """A picture with three bytes for each pixel."""

    def __init__(self, rows):
        self.rows = [bytearray(row) for row in rows]
        self.width, self.height = len(rows[0]) // 3, len(rows)

    def rectangle(self, left, top, width, height, color, strength=1.0):
        """Fills it with a color that lets through 1 - strength of what is there."""
        x0, x1 = max(left, 0), min(left + width, self.width)
        if x0 >= x1:
            return
        tables = [mixed(part, strength) for part in color]
        for row in self.rows[max(top, 0):max(min(top + height, self.height), 0)]:
            for channel in range(3):
                place = slice(3 * x0 + channel, 3 * x1, 3)
                row[place] = row[place].translate(tables[channel])

    def frame(self, left, top, width, height, color):
        for box in (left, top, width, 1), (left, top + height - 1, width, 1), (left, top, 1, height), (left + width - 1, top, 1, height):
            self.rectangle(*box, color)

    def number(self, left, top, number, color):
        """Writes it on a black ground."""
        text = str(number)
        self.rectangle(left - 1, top - 1, 4 * len(text) + 1, 7, BLACK, 0.6)
        for i, digit in enumerate(text):
            for y, bits in enumerate(DIGITS[int(digit)]):
                for x in range(3):
                    if bits >> 2 - x & 1:
                        self.rectangle(left + 4 * i + x, top + y, 1, 1, color)

    def png(self, scale):
        if scale == 1:
            return gfx.write_rgb_png(self.width, [bytes(row) for row in self.rows])
        rows = [b"".join(bytes(row[i:i + 3]) * scale for i in range(0, len(row), 3)) for row in self.rows]
        return gfx.write_rgb_png(self.width * scale, [row for row in rows for _ in range(scale)])


# ---- the layers

def placed(room, layer, width, height):
    """The rows of a layer in the room: repeated if the game does it, else with nothing where it ends."""
    rows = room.layer_rows(layer)
    if room.area.layerMode & maps.WRAPS[layer]:
        return [(rows[y % len(rows)] * (width // len(rows[0]) + 1))[:width] for y in range(height)]
    return [(rows[y] if y < len(rows) else b"").ljust(width, b"\0")[:width] for y in range(height)]


def draw_layers(room):
    """All layers of a room one over the other, as rows of colors."""
    main = room.layers[MAIN]
    width, height, colors = main.columns * CELL, main.rows * CELL, [bytes(color) for color in room.colors]
    order = [layer for layer in room.order if room.layers[layer]]
    layers, blend = [placed(room, layer, width, height) for layer in order], room.blend
    mixed = {}

    def color(pixels):
        """The color of what the layers have at a place, from the front to the back."""
        there = [(layer, pixel) for layer, pixel in zip(order, pixels) if pixel] + [("backdrop", 0)]
        front = colors[there[0][1]]
        if blend and there[0][0] in blend.over and there[1:] and there[1][0] in blend.under:
            return bytes(min(255, (a * blend.eva + b * blend.evb) // 16) for a, b in zip(front, colors[there[1][1]]))
        return front

    out = []
    for rows in zip(*layers):
        line = []
        for pixels in zip(*rows):
            if pixels not in mixed:
                mixed[pixels] = color(pixels)
            line.append(mixed[pixels])
        out.append(b"".join(line))
    return out


def draw_layer(room, layer):
    if not room.layers[layer]:
        return None
    colors = [bytes(color) for color in room.colors]
    return [b"".join(map(colors.__getitem__, row)) for row in room.layer_rows(layer)]


# ---- what lies in the room

def height_color(floor):
    """From blue for the lowest floor over green to red."""
    part = min(floor, HIGHEST_FLOOR) / HIGHEST_FLOOR
    return (int(255 * max(0, 2 * part - 1)), int(255 * (1 - abs(2 * part - 1))), int(255 * max(0, 1 - 2 * part)))


def level_of(tile):
    """The height in 8 pixels at which one stands on a cell."""
    block = 0 if tile["height"] else tile["top"]  # one that leaves no room below it: one can only be on it
    return (tile["floor"] + block) * (2 if tile["doubled"] else 1)


def draw_cell(canvas, left, top, tile):
    """A cell of the collision: a dict of the fields of MapTile."""
    level = level_of(tile)
    canvas.rectangle(left, top, CELL - 1, CELL - 1, height_color(level), 0.35)
    if tile["top"]:
        for i in range(CELL - 1):
            canvas.rectangle(left + i, top + i, 1, 1, BLACK, 0.8)
            canvas.rectangle(left + CELL - 2 - i, top + i, 1, 1, BLACK, 0.8)
    if tile["kind"]:
        canvas.frame(left, top, CELL - 1, CELL - 1, MAGENTA)
    if level:
        canvas.number(left + 2, top + 2, level, WHITE)


def draw_collision(canvas, room):
    for y, row in enumerate(room.grid.cells):
        for x, number in enumerate(row):
            level = level_of(room.grid_tiles[number])
            draw_cell(canvas, x * CELL, y * CELL - (0 if level > HIGHEST_FLOOR else level * 8), room.grid_tiles[number])


def draw_zones(canvas, room):
    for number, row in enumerate(room.list("zones")):
        (left, top, width, depth), height = maps.box_of_zone(row), maps.value_of(row["height"])
        canvas.rectangle(left, top, width, depth, CYAN, 0.25)
        canvas.frame(left, top, width, depth, CYAN)
        if 0 < height & 0x7F < ENDLESS:
            canvas.frame(left, top - (height & 0x7F) * 8, width, depth, tuple(part // 2 for part in CYAN))
        canvas.number(left + 3, top + 3, number, CYAN)


def draw_blocks(canvas, room):
    for row in room.list("blocks"):
        color = WHITE if maps.value_of(row["kind"]) & maps.BEAN_SPOTS else ORANGE
        canvas.rectangle(*maps.box_of_block(row), color, 0.4)
        canvas.frame(*maps.box_of_block(row), color)


def draw_objects(canvas, room):
    for number, row in enumerate(room.list("objects")[BROS:], BROS):
        x, y, z = maps.place_of_object(row)
        color = OBJECT_COLORS.get(maps.value_of(row["flags"]) >> 19 & 7, OTHER_OBJECT)
        canvas.rectangle(x - 5, y - z - 5, 11, 11, color, 0.5)
        canvas.frame(x - 5, y - z - 5, 11, 11, BLACK)
        canvas.number(x - 2 * len(str(number)) + 1, y - z - 2, number, WHITE)


OVERLAYS = {"collision": draw_collision, "zones": draw_zones, "blocks": draw_blocks, "objects": draw_objects}


def render(room, layer=None, overlays=(), scale=1):
    """The PNG of a room, or None if it has no such layer."""
    rows = draw_layers(room) if layer is None else draw_layer(room, layer)
    return rows and paint(room, rows, overlays, scale)


def paint(room, rows, overlays, scale):
    """The PNG of these rows of a room, with what lies in it."""
    canvas = Canvas(rows)
    for name in overlays:
        if name != "collision" or room.grid:
            OVERLAYS[name](canvas, room)
    return canvas.png(scale)


GAME = []                 # the maps, once for each process


def write(job):
    number, path, options = job
    if not GAME:
        GAME.append(maps.Maps())
    room = GAME[0].room(number)
    png = render(room, *options)
    if png:
        with open(path, "wb") as f:
            f.write(png)
    return number, room.title, png is not None


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("room", type=int, nargs="?")
    parser.add_argument("out", nargs="?", metavar="out.png")
    parser.add_argument("--all", metavar="FOLDER")
    parser.add_argument("--list", action="store_true")
    parser.add_argument("--layer", choices=[*map(str, LAYERS), "all"], default="all")
    parser.add_argument("--scale", type=int, default=1, metavar="N")
    for name in OVERLAYS:
        parser.add_argument(f"--{name}", action="store_true")
    args = parser.parse_args()
    if args.list:
        game = maps.Maps()
        for number in range(len(game.areas)):
            print(f"{number:3}  {game.room(number).title}")
        return
    if bool(args.all) == bool(args.out) or args.scale < 1:
        parser.error("give a room and a file, or --all and a folder" if args.scale > 0 else "--scale is 1 or more")
    options = None if args.layer == "all" else int(args.layer), [name for name in OVERLAYS if getattr(args, name)], args.scale
    if args.out:
        number, title, drawn = write((args.room, args.out, options))
        if not drawn:
            sys.exit(f"room {number} ({title}) has no layer {args.layer}")
        print(f"{args.out}: room {number}, {title}")
        return
    os.makedirs(args.all, exist_ok=True)
    jobs = [(number, os.path.join(args.all, f"room_{number:03}.png"), options) for number in range(len(maps.Maps().areas))]
    with ProcessPoolExecutor() as pool:
        done = [drawn for _, _, drawn in pool.map(write, jobs, chunksize=8)]
    print(f"{args.all}: {sum(done)} of {len(done)} rooms")


if __name__ == "__main__":
    main()
