#!/usr/bin/env python3
"""The maps of the rooms in Tiled (mapeditor.org): writes a room as a .tmx file, and reads it back.

    python3 tools/tiled_map.py export 40 castle_town/         room_040.tmx, and its two tilesets (.tsx, .png)
    python3 tools/tiled_map.py import castle_town/room_040.tmx changed/
                                                              the files for data/, and says what is different there
    python3 tools/tiled_map.py import castle_town/room_040.tmx --check            only says it: 1 if something is different
    python3 tools/tiled_map.py check [ROOM ...]               exports and imports rooms (default: all) and compares them with data/

What is in the .tmx file:

  Layer0 Layer1 Layer2        the metatiles of BG1, BG2 and the main layer. They are as large as `columns` and `rows` of the layer
                              say, which can be less than the map has: what is outside of that stays empty
  Collision                   a number for each cell, from a tileset of its own, whose tiles have the fields of MapTile. The cells
                              are on the ground: what one sees of a higher floor is further up
  Objects Zones Blocks        the lists of data/field/room_objs.s, room_zones.s and room_blocks.s in their order, with the fields
                              as they are there. They are where the game shows them: with the height subtracted from y

To move something, drag it (zones by whole cells), or change its cell and offset; its height is only in the fields. A copy of an
object becomes a new row. How many rows there are is also in the header of the list, which you have to change yourself.

Save the tile layers as CSV, as they are. A layout has no place for turned tiles."""
import argparse
import functools
import os
import re
import sys
import tempfile
import xml.etree.ElementTree as ElementTree
from collections import Counter
from concurrent.futures import ProcessPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gfx  # noqa: E402
import maps  # noqa: E402
import render_map  # noqa: E402
from datatypes import parse_type  # noqa: E402
from extract import ROOM_LISTS, flatten, number_rows, rows  # noqa: E402
from maps import CELL, LAYERS, METATILES  # noqa: E402

VERSION = "1.10"          # of the format
SHEET_COLUMNS = {"metatiles": 32, "collision": 16}
PLACE = "exportedAt"      # a property: where an object was, to see whether it has been moved
LAYER_NAMES = {"objects": "Objects", "zones": "Zones", "blocks": "Blocks"}
COLORS = {"objects": "#50ff50", "zones": "#00ffff", "blocks": "#ff9600"}
ROW_TYPES = {"objects": ("room.objs", "objs"), "zones": ("room.zones", "zones"), "blocks": ("room.blocks", "blocks")}


class Problem(Exception):
    """Something in a .tmx file that the game has no place for."""


def file_name(room, rest):
    return f"room_{room.number:03}{rest}"


def box_of(kind, row):
    """(left, top, width, height) in pixels; an object is a point."""
    if kind == "objects":
        x, y, z = maps.place_of_object(row)
        return x, y - z, 0, 0
    return maps.box_of_zone(row) if kind == "zones" else maps.box_of_block(row)


# ---- export

def add_properties(parent, values):
    """Numbers as such, everything else as text."""
    properties = ElementTree.SubElement(parent, "properties")
    for name, value in values.items():
        number = {"type": "int"} if re.fullmatch(r"-?\d+", str(value)) else {}
        ElementTree.SubElement(properties, "property", name=name, **number, value=str(value))


def write_xml(path, root):
    ElementTree.indent(root, " ")
    ElementTree.ElementTree(root).write(path, encoding="UTF-8", xml_declaration=True)


def metatile_sheet(room):
    columns, lines = SHEET_COLUMNS["metatiles"], []
    for first in range(0, METATILES, columns):
        pictures = [room.metatile(number) for number in range(first, first + columns)]
        lines += [b"".join(picture[y] for picture in pictures) for y in range(CELL)]
    return gfx.write_png(columns * CELL, lines, room.colors, 0)


def collision_sheet(room):
    columns, count = SHEET_COLUMNS["collision"], len(room.grid_tiles)
    canvas = render_map.Canvas([b"\x80" * 3 * columns * CELL] * (-(-count // columns) * CELL))
    for number, tile in enumerate(room.grid_tiles):
        render_map.draw_cell(canvas, number % columns * CELL, number // columns * CELL, tile)
    return canvas.png(1)


def write_tileset(folder, room, name, count, png, fields=()):
    """A .tsx file and its picture."""
    columns = SHEET_COLUMNS[name]
    root = ElementTree.Element("tileset", version=VERSION, name=file_name(room, f"_{name}"), tilewidth=str(CELL), tileheight=str(CELL),
                               tilecount=str(count), columns=str(columns))
    ElementTree.SubElement(root, "image", source=file_name(room, f"_{name}.png"), width=str(columns * CELL),
                           height=str(-(-count // columns) * CELL))
    for number, tile in enumerate(fields):
        if any(tile.values()):
            add_properties(ElementTree.SubElement(root, "tile", id=str(number)), {field: value for field, value in tile.items() if value})
    write_xml(os.path.join(folder, file_name(room, f"_{name}.tsx")), root)
    with open(os.path.join(folder, file_name(room, f"_{name}.png")), "wb") as f:
        f.write(png)


def export(room, folder, tilesets=True):
    """Writes the room and returns the path of its .tmx file."""
    os.makedirs(folder, exist_ok=True)
    if tilesets:
        write_tileset(folder, room, "metatiles", METATILES, metatile_sheet(room))
        write_tileset(folder, room, "collision", len(room.grid_tiles), collision_sheet(room), room.grid_tiles)
    grids = [grid for grid in (*room.layers, room.grid) if grid]
    width, height = max((grid.columns for grid in grids), default=maps.SCREEN[0]), max((grid.rows for grid in grids), default=maps.SCREEN[1])
    root = ElementTree.Element("map", version=VERSION, orientation="orthogonal", renderorder="right-down", width=str(width), height=str(height),
                               tilewidth=str(CELL), tileheight=str(CELL), infinite="0", backgroundcolor="#{:02x}{:02x}{:02x}".format(*room.colors[0]))
    add_properties(root, {"room": room.number, "place": room.title})
    for name, first in ("metatiles", 1), ("collision", 1 + METATILES):
        ElementTree.SubElement(root, "tileset", firstgid=str(first), source=file_name(room, f"_{name}.tsx"))
    ids = iter(range(1, 1 << 16))

    def add_tiles(name, grid, first, **look):
        layer = ElementTree.SubElement(root, "layer", id=str(next(ids)), name=name, width=str(width), height=str(height), **look)
        add_properties(layer, {"name": grid.name, "columns": grid.columns, "rows": grid.rows})
        lines = [[first + number for number in row] + [0] * (width - grid.columns) for row in grid.cells] + [[0] * width] * (height - grid.rows)
        ElementTree.SubElement(layer, "data", encoding="csv").text = "\n" + ",\n".join(",".join(map(str, line)) for line in lines) + "\n"

    for number in reversed(room.order):  # the first one in the file is behind the others
        if room.layers[number]:
            add_tiles(f"Layer{number}", room.layers[number], 1)
    if room.grid:
        add_tiles("Collision", room.grid, 1 + METATILES, visible="0", opacity="0.6")
    objects = iter(range(1, 1 << 16))
    for kind, name in LAYER_NAMES.items():
        group = ElementTree.SubElement(root, "objectgroup", id=str(next(ids)), name=name, color=COLORS[kind], draworder="index")
        add_properties(group, {"name": room.list_name(kind)})
        for number, row in enumerate(room.list(kind)):
            left, top, *size = box_of(kind, row)
            extent = {} if kind == "objects" else {"width": str(size[0]), "height": str(size[1])}
            element = ElementTree.SubElement(group, "object", id=str(next(objects)), name=str(number), x=str(left), y=str(top), **extent)
            add_properties(element, {**row, PLACE: " ".join(map(str, (left, top, *size)))})
            if kind == "objects":
                ElementTree.SubElement(element, "point")
    root.set("nextlayerid", str(next(ids)))
    root.set("nextobjectid", str(next(objects)))
    path = os.path.join(folder, file_name(room, ".tmx"))
    write_xml(path, root)
    return path


# ---- import

def properties_of(element):
    """A text of several lines is not in the attribute but between the tags."""
    return {p.get("name"): p.get("value", p.text or "") for p in element.findall("properties/property")}


def read_tiles(layer, first, count, name):
    """The rows of numbers of a tile layer."""
    data, properties = layer.find("data"), properties_of(layer)
    if data is None or data.get("encoding") != "csv" or data.find("chunk") is not None:
        raise Problem(f"{name}: save the map with a fixed size, and its tile layers as CSV")
    columns, height, width = int(properties["columns"]), int(properties["rows"]), int(layer.get("width"))
    numbers = [int(n) for n in data.text.split(",")]
    lines = [numbers[i:i + width] for i in range(0, len(numbers), width)]
    if columns > width or height > len(lines):
        raise Problem(f"{name}: the map is smaller than the {columns}x{height} cells of this layer")
    for y, line in enumerate(lines):
        for x, number in enumerate(line):
            if number and (x >= columns or y >= height):
                raise Problem(f"{name}: there is a tile at {x}, {y}, but the layer has only {columns}x{height} cells")
            if number and not first <= number < first + count:
                raise Problem(f"{name}: the tile at {x}, {y} is turned or of another tileset")
    return [[max(number - first, 0) for number in line[:columns]] for line in lines[:height]]  # an erased one becomes 0


def split_place(pixels, field):
    """The cell and the offset in it, which has five bits with a sign: it reaches up to 16 pixels beyond the edge of the room."""
    cell = max(pixels // CELL, 0)
    if pixels < -CELL or cell > 255:
        raise Problem(f"{field} would be {pixels // CELL}, but it has to be from 0 to 255")
    return str(cell), pixels - cell * CELL & 0x1F


def move(kind, row, before, now):
    """Changes the cells and offsets of a row for a box that has been moved or, if it is a zone, made larger."""
    dx, dy = now[0] - before[0], now[1] - before[1]
    if kind == "zones":
        for field, old, new in zip(("cellX", "cellY", "width", "depth"), before, now):
            cells = maps.value_of(row[field]) + round((new - old) / CELL)
            if not 0 <= cells < 256:
                raise Problem(f"{field} would be {cells}, but it has to be from 0 to 255")
            row[field] = str(cells)
        return
    x, y, _ = maps.place_of_object(row) if kind == "objects" else maps.place_of_block(row)
    (row["cellX"], offset_x), (row["cellY"], offset_y) = split_place(x + dx, "cellX"), split_place(y + dy, "cellY")
    if kind == "objects":
        for field, offset in ("offsetX", offset_x), ("offsetY", offset_y):
            row[field] = str(maps.value_of(row[field]) & ~0x1F | offset)
    else:
        row["cellZ"], row["offsets0"], row["offsets1"] = map(str, maps.block_offsets(row, offset_x, offset_y))


@functools.lru_cache(None)
def fields_of(kind):
    """[(name, size)] of a row."""
    block, name = ROW_TYPES[kind]
    return [(value.name, value.size) for value in flatten(parse_type(ROOM_LISTS[block][2][name]))]


def read_objects(group, kind):
    """The rows of a list."""
    found = []
    for element in group.findall("object"):
        properties, where = properties_of(element), f"{LAYER_NAMES[kind]}, {element.get('name') or 'without a name'} (id {element.get('id')})"
        missing = [name for name, _ in fields_of(kind) if not properties.get(name)]
        if missing:
            raise Problem(f"{where}: {', '.join(missing)} is missing. Make new ones by copying others")
        row = {name: properties[name].strip() for name, _ in fields_of(kind)}
        try:
            now = [round(float(element.get(name, 0))) for name in ("x", "y", "width", "height")]
            before = [int(n) for n in properties[PLACE].split()] if PLACE in properties else list(box_of(kind, row))
            if now[:2] != before[:2] or kind == "zones" and now != before:
                move(kind, row, before, now)
        except (Problem, KeyError) as error:
            raise Problem(f"{where}: {error}") from None
        found.append(row)
    return found


def list_lines(kind, found):
    """The rows as they are in data/field/."""
    return "".join(line for row in found for line in rows([(size, row[name]) for name, size in fields_of(kind)]))


def read_map(game, path):
    """The room of a .tmx file, and what each of its parts is now: {name of the layer: rows}."""
    root = ElementTree.parse(path).getroot()
    properties = properties_of(root)
    if "room" not in properties:
        raise Problem(f"{path}: the map has no property `room`, so it is not from this tool")
    room, parts = game.room(int(properties["room"])), {}
    first = {name: int(tileset.get("firstgid")) for tileset in root.findall("tileset") for name in SHEET_COLUMNS
             if (tileset.get("source") or "").endswith(f"_{name}.tsx")}
    layers = {layer.get("name"): layer for layer in [*root.iter("layer"), *root.iter("objectgroup")]}
    for number in LAYERS:
        if room.layers[number]:
            parts[f"Layer{number}"] = "metatiles", METATILES
    if room.grid:
        parts["Collision"] = "collision", len(room.grid_tiles)
    missing = [name for name in (*parts, *LAYER_NAMES.values()) if name not in layers]
    if missing:
        raise Problem(f"the map has no layer {', '.join(missing)}")
    found = {name: read_tiles(layers[name], first[tileset], count, name) for name, (tileset, count) in parts.items()}
    return room, found | {name: read_objects(layers[name], kind) for kind, name in LAYER_NAMES.items()}


def results(room, parts):
    """For each part: (its name, the file for it, what is in there, where it belongs, how many of its rows or cells are different)."""
    def changes(old, new):
        """At least 1, as the files are different."""
        return max(1, sum(a != b for a, b in zip(old, new)) + abs(len(old) - len(new)))

    for name, found in parts.items():
        if name.startswith("Layer"):
            old = room.layers[int(name[-1])]
            try:
                data = maps.encode_layout(found)
            except ValueError as error:
                raise Problem(f"{name}: {error}") from None
            path = room.maps.path(old.name, "map")
            different = changes(sum(old.cells, []), sum(found, [])) if data != maps.read(path) else 0
            yield name, f"{old.name}.map", data, os.path.relpath(path, maps.ROOT), different
        elif name == "Collision":
            old, text = room.grid, "".join(number_rows(".byte", sum(found, []), len(found[0])))
            different = changes(sum(old.cells, []), sum(found, [])) if text != room.maps.grid_texts[old.name] else 0
            yield name, f"{old.name}.s", f"{old.name}:\n{text}".encode(), "data/maps/collision.s", different
        else:
            kind = name.lower()
            label, text = room.list_name(kind), list_lines(kind, found)
            different = changes(room.list(kind), found) if text != room.maps.lists(kind).get(label, ((), ""))[1] else 0
            head = f"{label}:\n\t@ {', '.join(field for field, _ in fields_of(kind))}\n"
            yield name, f"{label}.s", (head + text).encode(), f"data/field/{maps.LISTS[kind][0]}.s", different


def import_map(path, folder):
    """Says what is different, writes the files if there is a folder for them, and returns whether all is as in data/."""
    game = maps.Maps()
    room, parts = read_map(game, path)
    same = True
    for name, file, data, target, different in list(results(room, parts)):
        unit = "rows" if name in LAYER_NAMES.values() else "cells"
        print(f"{name:<10} {f'{different} {unit} are different' if different else 'as in data/':<28} {target} ({file.rsplit('.', 1)[0]})")
        if name in LAYER_NAMES.values() and len(parts[name]) != len(room.list(name.lower())):
            print(f"{'':10} {len(parts[name])} rows instead of {len(room.list(name.lower()))}: change the number in the header behind the list as well")
        same &= not different
        if folder:
            os.makedirs(folder, exist_ok=True)
            with open(os.path.join(folder, file), "wb") as f:
                f.write(data)
    return same


# ---- check

GAME = []                 # the maps, once for each process


def check_room(number):
    """[(part, whether it is the same, how large it is)]: of the files as they come out of an export and an import."""
    if not GAME:
        GAME.append(maps.Maps())
    with tempfile.TemporaryDirectory() as folder:
        room, parts = read_map(GAME[0], export(GAME[0].room(number), folder, tilesets=False))
    return number, [(name, not different, len(found) if name in LAYER_NAMES.values() else sum(map(len, found)))
                    for (name, _, _, _, different), found in zip(results(room, parts), parts.values())]


def check(numbers):
    """Exports and imports the rooms. All comes back as it is in data/: the files of the layers byte for byte, the others as text."""
    same, total, size, wrong = Counter(), Counter(), Counter(), []
    numbers = numbers or range(len(maps.Maps().areas))
    with ProcessPoolExecutor() as pool:
        for number, parts in pool.map(check_room, numbers, chunksize=8):
            for name, good, count in parts:
                total[name] += 1
                same[name] += good
                size[name] += count
                wrong += [f"room {number}, {name}"] * (not good)
    for name in total:
        print(f"{name:<10} {same[name]:>4} of {total[name]:>4} rooms the same, {size[name]:>7} {'rows' if name in LAYER_NAMES.values() else 'cells'}")
    print("\n".join(f"different: {text}" for text in wrong) or f"{len(numbers)} rooms: everything is the same")
    return not wrong


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    command = commands.add_parser("export")
    command.add_argument("room", type=int)
    command.add_argument("folder")
    command = commands.add_parser("import")
    command.add_argument("map", metavar="room.tmx")
    command.add_argument("folder", nargs="?")
    command.add_argument("--check", action="store_true")
    command = commands.add_parser("check")
    command.add_argument("rooms", type=int, nargs="*", metavar="room")
    args = parser.parse_args()
    if args.command == "export":
        room = maps.Maps().room(args.room)
        print(f"{export(room, args.folder)}: room {room.number}, {room.title}")
    elif args.command == "check":
        sys.exit(not check(args.rooms))
    elif bool(args.folder) == args.check:
        parser.error("import: give a folder or --check")
    else:
        try:
            same = import_map(args.map, args.folder)
        except (Problem, ElementTree.ParseError, OSError) as error:
            sys.exit(f"{args.map}: {error}")
        sys.exit(args.check and not same)


if __name__ == "__main__":
    main()
