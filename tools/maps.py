"""The maps of the rooms, for tools/render_map.py and tools/tiled_map.py: their layers, colors, collision, objects, zones and
blocks, read from data/ with your changes. Which of them belong to a room is in the tables of baserom.gba.

A map has three layers of metatiles (16x16 pixels), numbered as in the names of their files: 0 is BG1, 1 BG2, and 2 the main
one, which is as large as the room. A layout (.map) has

    u8 screens across, u8 screens down (a screen is 15x10 metatiles)
    the rows, each filled up with zeros to a multiple of four metatiles: one byte with the upper two bits of four numbers,
    the first one in the highest bits, and the lower eight bits of each of them
    zeros up to a multiple of four bytes"""
import functools
import os
import re
import struct
import sys
from collections import namedtuple

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import constants  # noqa: E402
import gfx  # noqa: E402
import palettes  # noqa: E402
import texts  # noqa: E402
from symbols import load_programs  # noqa: E402
from tile_colors import NO_LAYOUT, NO_TILE_PART, PART_TILES, Tables  # noqa: E402

CELL = 16                 # pixels
SCREEN = 15, 10           # metatiles
LAYERS = range(3)
MAIN = 2                  # of them
METATILES = 1024          # of a map, without those for its changes
CHANGE_METATILES = 256
NO_METATILES = 0xFFFF     # MetatilePair: this half has none
NO_NAME = "no name"       # Room.title of a room without one
BEAN_SPOTS = 0x80         # BlockKind: a place where the Bros. can dig, not a block
LAYOUT_LIMIT = 1024       # a layout has 10 bits for a number
# AreaEntry.flags & 0x60 (include/struct/area_entry.h): the layers from the front to the back
ORDER_MASK, ORDERS = 0x60, {0x00: (0, 1, 2), 0x20: (0, 2, 1), 0x40: (2, 0, 1), 0x60: (0, 1, 2)}
# AreaEntry.layerMode: whether BG1 and BG2 are repeated
WRAPS = {0: 0x800, 1: 0x400, 2: 0}
TILE_FIELDS = "floorSlope", "kind", "openTop", "floor", "height", "blockShape", "top", "prio", "prioTop", "prioFinal", "layers", "doubled"
# The lists of a room: what the unit in data/field/ is called, the field of the area, the table of the headers
LISTS = {"objects": ("room_objs", "objList", "gRoomObjLists", "objs"), "zones": ("room_zones", "zones", "gRoomZoneTables", "zones"),
         "blocks": ("room_blocks", "blocks", "gRoomBlockTables", "blocks")}

Layout = namedtuple("Layout", "name columns rows cells")     # cells: a list of numbers for each row
Blend = namedtuple("Blend", "over under eva evb")            # the layers that are mixed with which others (bit 5: the backdrop)


def decode_layout(data):
    """(columns, rows, cells) of a .map file."""
    columns, rows = data[0] * SCREEN[0], data[1] * SCREEN[1]
    groups, cells, pos = (columns + 3) // 4, [], 2
    for _ in range(rows):
        row = []
        for _ in range(groups):
            high, *low = data[pos:pos + 5]
            row += [high << 2 & 0x300 | low[0], high << 4 & 0x300 | low[1], high << 6 & 0x300 | low[2], high << 8 & 0x300 | low[3]]
            pos += 5
        cells.append(row[:columns])
    return columns, rows, cells


def encode_layout(cells):
    """The .map file for the rows of a layer."""
    columns, rows = len(cells[0]), len(cells)
    if columns % SCREEN[0] or rows % SCREEN[1]:
        raise ValueError(f"{columns}x{rows} cells: a layer consists of whole screens of {SCREEN[0]}x{SCREEN[1]}")
    out = bytearray([columns // SCREEN[0], rows // SCREEN[1]])
    for row in cells:
        if max(row) >= LAYOUT_LIMIT:
            raise ValueError(f"metatile {max(row)}: a layout has only numbers up to {LAYOUT_LIMIT - 1}")
        row = row + [0] * (-columns % 4)
        for a, b, c, d in zip(*[iter(row)] * 4):
            out += bytes([a >> 2 & 0xC0 | b >> 4 & 0x30 | c >> 6 & 0xC | d >> 8, a & 0xFF, b & 0xFF, c & 0xFF, d & 0xFF])
    return bytes(out + bytes(-len(out) % 4))


def value_of(text):
    """The number that an expression of data/field/*.s stands for: `DEF_HAS_TILE_MAP | 8`, `FIELD_OBJ_CHAR << 19 | 1`."""
    numbers = constants.constants()[2]
    return eval(re.sub(r"[A-Za-z_]\w*", lambda m: m[0] if m[0].startswith("0x") else str(numbers[m[0]]), text), {"__builtins__": {}})


def read(path, mode="rb"):
    with open(path, mode, **({} if "b" in mode else {"encoding": "latin-1"})) as f:
        return f.read()


class Maps:
    def __init__(self):
        rom = os.path.join(ROOT, "baserom.gba")
        if not os.path.exists(rom) or not os.path.exists(os.path.join(ROOT, "data/mlss.ld")):
            sys.exit("baserom.gba or data/ is missing: run configure.py first")
        self.program = load_programs()[0]
        self.tables = Tables(self.program, read(rom))
        self.areas = list(self.tables.areas())
        self.names = {int(address, 16): name for name, address in re.findall(r"PROVIDE\((\w+) = (\w+)\)", read(os.path.join(ROOT, "data/mlss.ld"), "r"))}
        self.names |= {a: s.name for a, s in self.tables.symbols}

    def entry(self, table, number, size):
        """The address of a row."""
        return self.tables.addresses[table] + size * number

    def file(self, address, extension):
        """The file in data/ for the symbol that is there."""
        unit = next(unit for start, end, unit, _ in self.program.unit_data if start <= address < end)
        return os.path.join(ROOT, unit, f"{self.names[address]}.{extension}")

    def path(self, name, extension):
        """The same for the name of a symbol."""
        return self.file(next(address for address, other in self.names.items() if other == name), extension)

    def room(self, number):
        if not 0 <= number < len(self.areas):
            sys.exit(f"there is no room {number}, they go from 0 to {len(self.areas) - 1}")
        return Room(self, number)

    # ---- what rooms share

    @functools.lru_cache(8)
    def tiles(self, tileset):
        """The tiles of the three parts of a tileset."""
        out = []
        for part in range(3):
            number = self.tables.u8(self.entry("gMapTilesetParts", 4 * tileset + part, 1))
            tiles = b"" if number == NO_TILE_PART else gfx.encode(read(self.file(self.tables.in_archive("gMapTilesets", number), "png")), 4)
            out += gfx.split_tiles(tiles[:PART_TILES * 32] + bytes(PART_TILES * 32 - len(tiles)), 4)
        return out

    @functools.lru_cache(8)
    def metatiles(self, pair, change_set):
        """Four BG entries for each metatile, and behind them those that only the changes of the map use."""
        at, tables = self.entry("gMapMetatilePairs", pair, 4), self.tables
        halves = [tables.u16(place) for place in (at, at + 2)]
        data = b"".join(bytes(METATILES * 4) if number == NO_METATILES else
                        read(self.file(tables.in_archive("gMapMetatileSets", number), "metatiles")) for number in halves)
        if change_set:
            number = tables.u16(self.entry("gMapChanges", change_set, 8) + 4)
            data += read(self.file(tables.in_archive("gMapChangeMetatileSets", number), "metatiles"))[:CHANGE_METATILES * 8]
        return [struct.unpack_from("<4H", data, i) for i in range(0, len(data) - 7, 8)]

    @functools.lru_cache(8)
    def colors(self, number):
        """The 240 colors of a map. The first one is behind everything; the first one of each 16 is transparent."""
        address = self.tables.in_archive("gMapPalettes", self.tables.u8(self.entry("gMapPaletteNumbers", number, 1)))
        return palettes.rgb(palettes.encode(read(self.file(address, "pal"), "r")))

    @functools.cached_property
    def grid_texts(self):
        """Name of a collision grid -> its lines in data/maps/collision.s."""
        return dict(re.findall(r"(?m)^(\w+):\n((?:\t\.byte .+\n)+)", read(os.path.join(ROOT, "data/maps/collision.s"), "r")))

    def grid(self, name):
        return [[int(n) for n in line.split(",")] for line in re.findall(r"\t\.byte (.+)", self.grid_texts[name])]

    @functools.cached_property
    def grid_tiles(self):
        """The tables gMapGridTiles_N of data/maps/tile_anims.s: a dict of the fields of MapTile for each number in a grid."""
        text = read(os.path.join(ROOT, "data/maps/tile_anims.s"), "r")
        found = re.findall(r"(?m)^(gMapGridTiles_\d+):\n((?:\tmap_tile.*\n)+)", text)
        fields = lambda line: {name: value_of(value) for name, value in re.findall(r"(\w+)=([^,@]+)", line)}
        tables = {name: [dict.fromkeys(TILE_FIELDS, 0) | fields(line) for line in body.splitlines()] for name, body in found}
        return [tables[self.names[self.tables.u32(self.entry("gMapGridTiles", number, 4))]]
                for number in range(self.tables.size_of("gMapGridTiles") // 4)]

    @functools.lru_cache(None)
    def lists(self, kind):
        """Name of a list -> (its fields, its lines) in data/field/room_*.s."""
        unit, _, _, name = LISTS[kind]
        found = re.findall(rf"(?m)^(\w+_{name}):\n\t@ (.+)\n((?:\t\.(?!global).+\n)+)", read(os.path.join(ROOT, f"data/field/{unit}.s"), "r"))
        return {label: (head.split(", "), body) for label, head, body in found}

    def list(self, kind, name):
        """The rows of a list, each a dict of the texts by the name of the field."""
        fields, text = self.lists(kind).get(name, ((), ""))
        values = [value.strip() for part in re.split(r"[;\n]", text) if part.strip() for value in re.sub(r"^\s*\.\w+ ", "", part).split(",")]
        return [dict(zip(fields, values[i:i + len(fields)])) for i in range(0, len(values), len(fields) or 1)]


class Room:
    """What belongs to a room. Its layers, or None where it has none, are `layers`, its collision grid is `grid`."""

    def __init__(self, maps, number):
        self.maps, self.number, self.area = maps, number, maps.areas[number]
        tables = maps.tables
        main, bg2, bg1, grid = tables.layouts_of(number)
        self.layers = [self.layout(n) for n in (bg1, bg2, main)]
        self.grid = None
        if grid != NO_LAYOUT:
            name = maps.names[tables.in_archive("gCollisionGrids", grid)]
            cells = maps.grid(name)
            self.grid = Layout(name, len(cells[0]), len(cells), cells)
        self.order = ORDERS[self.area.flags & ORDER_MASK]
        self.colors = maps.colors(self.area.palette)
        self.grid_tiles = maps.grid_tiles[self.area.collisionTiles]

    def layout(self, number):
        if number == NO_LAYOUT:
            return None
        address = self.maps.tables.in_archive("gMapLayouts", number)
        return Layout(self.maps.names[address], *decode_layout(read(self.maps.file(address, "map"))))

    @functools.cached_property
    def title(self):
        """The name of the place in English, as the game shows it. Some rooms have none."""
        tables, address = self.maps.tables, self.maps.entry("gAreaNames", self.area.area, 4)
        for _ in range(3):
            address = tables.u32(address)
            if not address:
                return NO_NAME
        text, _ = texts.decode(tables.rom, address - self.maps.program.base, address - self.maps.program.base + 64, False)
        return " ".join(re.sub(r"\{.*?\}", "", text).split())

    def list_name(self, kind):
        """How the list of the objects, zones or blocks is called in data/field/."""
        _, field, table, name = LISTS[kind]
        return f"{self.maps.names[self.maps.tables.u32(self.maps.entry(table, getattr(self.area, field), 4))]}_{name}"

    def list(self, kind):
        return self.maps.list(kind, self.list_name(kind))

    @functools.cached_property
    def metatiles(self):
        return self.maps.metatiles(self.area.metatileSet, self.area.changeSet)

    @functools.lru_cache(None)
    def metatile(self, number):
        """The 16 rows of a metatile: numbers of colors, 0 where it is transparent."""
        tiles, quarters = self.maps.tiles(self.area.tileset), []
        for entry in self.metatiles[number] if number < len(self.metatiles) else (0, 0, 0, 0):
            tile, bank = tiles[entry & 0x3FF] if entry & 0x3FF < len(tiles) else bytes(64), entry >> 12 << 4
            rows = [bytes(pixel and pixel | bank for pixel in tile[y:y + 8]) for y in range(0, 64, 8)]
            rows = [row[::-1] for row in rows] if entry & 0x400 else rows
            quarters.append(rows[::-1] if entry & 0x800 else rows)
        return [a + b for a, b in zip(quarters[0] + quarters[2], quarters[1] + quarters[3])]

    def layer_rows(self, layer):
        """The pixels of a layer, as the metatiles have them."""
        out = []
        for row in self.layers[layer].cells:
            pictures = [self.metatile(number) for number in row]
            out += [b"".join(picture[y] for picture in pictures) for y in range(CELL)]
        return out

    @functools.cached_property
    def blend(self):
        """How the map begins to mix its layers, or None."""
        tables = self.maps.tables
        entry = self.maps.entry("gMapBlendAnims", self.area.blendAnim, 8)
        targets, keys = tables.u16(entry), tables.u32(entry + 4)
        if not keys:
            return None
        key = tables.u32(keys)
        bits = lambda mask: {layer for layer in LAYERS if mask >> layer + 1 & 1} | ({"backdrop"} if mask & 0x20 else set())
        return Blend(bits(targets & 0x3F), bits(targets >> 6 & 0x3F), min(key & 31, 16), min(key >> 5 & 31, 16))


def place_of_object(row):
    """(x, y, z) in pixels of a row of the objects (obj_load_def)."""
    cell_x, cell_y, cell_z, a, b = (value_of(row[name]) for name in ("cellX", "cellY", "cellZ", "offsetX", "offsetY"))
    z = b >> 2 & 0x18 | a >> 5
    return cell_x * CELL + signed(a), cell_y * CELL + signed(b), (cell_z & 0x7F) * 8 + (z - 0x20 if b & 0x40 else z)


def place_of_block(row):
    """(x, y, z) in pixels of a row of the blocks (Block::Block): the offsets have five bits for each axis."""
    cell_x, cell_y, cell_z, a, b = (value_of(row[name]) for name in ("cellX", "cellY", "cellZ", "offsets0", "offsets1"))
    bits = cell_z >> 7 | a << 1 | b << 9
    return cell_x * CELL + signed(bits), cell_y * CELL + signed(bits >> 5), (cell_z & 0x7F) * 8 + signed(bits >> 10)


def block_offsets(row, x, y):
    """(cellZ, offsets0, offsets1) of a row of the blocks with other offsets from the cell."""
    cell_z, a, b = (value_of(row[name]) for name in ("cellZ", "offsets0", "offsets1"))
    return cell_z & 0x7F | (x & 1) << 7, x >> 1 & 0xF | (y & 0xF) << 4, b & ~1 | y >> 4 & 1


def box_of_zone(row):
    """(left, top, width, height) in pixels of the floor of a zone."""
    x, y, width, depth, z = (value_of(row[name]) for name in ("cellX", "cellY", "width", "depth", "z"))
    return x * CELL, y * CELL - (z & 0x7F) * 8, width * CELL, depth * CELL


def box_of_block(row):
    """(left, top, width, height) in pixels of what is seen of it: the cell of a bean spot, or the sprite of a block."""
    x, y, z = place_of_block(row)
    return (x, y - z, CELL, CELL) if value_of(row["kind"]) & BEAN_SPOTS else (x - 8, y - z - 24, 16, 24)


def signed(number):
    """The lowest five bits, the upper one of them being the sign."""
    return (number & 0x1F) - (number << 1 & 0x20)
