"""Which palettes the tiles in the ROM are drawn with, for the colors of their pictures (tools/gfx.py), and the tables of the
sprites (tools/preview_sprite.py).

The sprites say it in gSpriteTables, the maps and the backgrounds of the battles in their tables (gAreaEntryTable, gBattleBgs)
and metatiles, the screens in their tilemaps (SCREENS). Of several palettes for the same tiles the first one counts. What is
left has the colors of its namesake: gBlizzardTiles those of gBlizzardPalette. Tiles that are in none of these are gray."""
import bisect
import functools
import re
import struct
from collections import Counter, namedtuple

import pack
import sprites

# Tiles of a screen -> its palettes, and how the names of its tilemaps begin
SCREENS = {
    "gPauseBgTiles": ("gPausePalettes", "gPause"),
    "gSaveBgTiles": ("gSavePalettes", "gSave|gFileSelect|gGameOver"),
    "gShopBgTiles": ("gShopPalettes", "gShop"),
    "gResultTiles": ("gResultPalettes", "gResult"),
    "gCartTiles": ("gCartPalette", "gCart"),
    "gTitleBgTiles": ("gTitleBgPalette", "gTitle"),
    "gFieldBgTiles": ("gFieldBgPalette", "gField|gBonusResult"),
    "gBattleBgTiles": ("gBattleBgPalette", "gBattle"),
}
# Tiles with words, NAME and the language, are in VRAM behind those of the screen: at which tile
WORDS = {"gPauseBgTiles": 448, "gSaveBgTiles": 160}
LANGUAGES = ["En", "Fr", "De", "It", "Es"]
NO_TILE_PART = 0xFF
PART_TILES = 256                    # of a tileset
ANIM_LAST, FRAME_LAST = 0x80, 0x8000

NO_LAYOUT = 0xFFFF                  # MapLayoutSet: the map has no such layer or no grid
AREA = struct.Struct("<12B6H")      # AreaEntry (include/struct/area_entry.h), music and blocks being bit fields

# A sprite of gSpriteTables: where its parts are, and how many palettes it has. `tiles` and `cells` are 0 if nothing is there
Entry = namedtuple("Entry", "palette bright palettes tiles cells header unpacked")
Area = namedtuple("Area", "area layout flags tileset metatileSet palette collisionTiles tileAnims paletteAnims blendAnim changeSet lineScroll "
                  "layerMode zones objList layerOffset music blocks")
Colors = namedtuple("Colors", "palette banks")  # the address of the palettes, and tile -> which of them


class Tables:
    """The tables in the ROM by their names in config/symbols.txt."""

    def __init__(self, program, rom):
        self.program, self.rom = program, rom
        self.symbols = sorted((a, s) for a, s in program.syms.items() if s.kind == "data")
        self.addresses = {s.name: a for a, s in self.symbols}

    def u8(self, address):
        return self.rom[address - self.program.base]

    def u16(self, address):
        return struct.unpack_from("<H", self.rom, address - self.program.base)[0]

    def u32(self, address):
        return struct.unpack_from("<I", self.rom, address - self.program.base)[0]

    def bytes_from(self, address):
        return self.rom[address - self.program.base:]

    def end_of(self, address):
        """The next symbol behind the one that is there."""
        return self.symbols[bisect.bisect_right(self.symbols, address, key=lambda s: s[0])][0]

    def size_of(self, name):
        address = self.addresses[name]
        return self.program.syms[address].size or self.end_of(address) - address

    def in_archive(self, name, number):
        """What entry `number` of a table of distances leads to."""
        start = self.addresses[name]
        return start + self.u32(start + 4 * number)

    # ---- maps

    def areas(self):
        """gAreaEntryTable: the maps of the rooms, and behind them the pictures of maps."""
        start = self.addresses["gAreaEntryTable"]
        for address in range(start, start + self.size_of("gAreaEntryTable") - AREA.size + 1, AREA.size):
            area = Area(*AREA.unpack_from(self.rom, address - self.program.base))
            if area.layout == 0xFF and area.area == 0xFF:
                return
            yield area

    def layouts_of(self, room):
        """gMapLayoutSets: the numbers of the main layer, BG2 and BG1 in gMapLayouts and of the grid in gCollisionGrids."""
        return struct.unpack_from("<4H", self.rom, self.addresses["gMapLayoutSets"] + 8 * room - self.program.base)

    # ---- sprites

    @functools.cached_property
    def banks(self):
        """gSpriteTables: a list of Entry for each bank."""
        names = "gSpriteTables", "gAnimSets", "gSpritePalettes", "gSpritePalettesBright", "gSpritePaletteCounts", "gTileArchives"
        count = self.size_of("gSpriteTables") // 4
        tables = [[self.u32(self.addresses[name] + 4 * bank) for bank in range(count)] for name in names]
        starts = sorted({a for table in tables for a in table} | {self.u32(a) for a in tables[2] + tables[3]} | {a for a, _ in self.symbols})
        end_of = lambda address: starts[bisect.bisect_right(starts, address)]
        return [[self.entry(word, end_of, *rest) for word in (self.u32(a) for a in range(table, end_of(table), 4))]
                for table, *rest in zip(*tables)]

    def entry(self, word, end_of, sets, palettes, bright, counts, archive):
        palette, tiles, number = word & 0x1FF, word >> 9 & 0x1FF, word >> 18 & 0x1FF
        header = self.u32(sets + 4 * number) if sets + 4 * number < end_of(sets) else 0
        tiles = archive + self.u32(archive + 4 * tiles) if archive + 4 * tiles < self.end_of(archive) else 0
        return Entry(self.u32(palettes + 4 * palette), self.u32(bright + 4 * palette), self.u8(counts + palette), tiles,
                     header and header - self.u16(header), header, bool(word >> 31))


class TileColors(Tables):
    """`colors` has the Colors of tiles by their address."""

    def __init__(self, program, rom):
        super().__init__(program, rom)
        self.colors = {}
        if "gSpriteTables" in self.addresses:
            self.add_sprites()
            self.add_maps()
        self.add_screens()
        self.add_namesakes()

    def add(self, tiles, palette, banks):
        self.colors.setdefault(tiles, Colors(palette, banks))

    def add_sprites(self):
        for entry in (entry for bank in self.banks for entry in bank if entry.tiles and entry.cells):  # those with 256 colors have no parts
            if entry.tiles in self.colors:
                continue
            sprite, _, _ = sprites.decode(self.bytes_from(entry.cells))
            banks = {}
            for part in (part for cell in sprite["cells"] for part in cell["parts"]):
                first, count = sprites.tiles_of(part, sprite["colors"])
                for tile in range(first, first + count):
                    banks.setdefault(tile, part.get("palette", 0))
            self.add(entry.tiles, entry.palette, banks)

    def add_maps(self):
        at = self.addresses
        for area in range(at["gAreaEntryTable"], at["gAreaEntryTable"] + self.size_of("gAreaEntryTable"), 24):
            tileset, metatiles, palette, anims = (self.u8(area + place) for place in (3, 4, 5, 7))
            pair = at["gMapMetatilePairs"] + 4 * metatiles
            self.add_map([self.u8(at["gMapTilesetParts"] + 4 * tileset + i) for i in range(3)], "gMapTilesets",
                         [self.in_archive("gMapMetatileSets", self.u16(pair + place)) for place in (0, 2)],
                         self.in_archive("gMapPalettes", self.u8(at["gMapPaletteNumbers"] + palette)), anims)
        for background in range(at["gBattleBgs"], at["gBattleBgs"] + self.size_of("gBattleBgs"), 12):
            tileset, metatiles, palette, anims = (self.u8(background + place) for place in (0, 1, 2, 4))
            self.add_map([self.u8(at["gBattleBgTilesetParts"] + 4 * tileset + i) for i in range(2)], "gBattleBgTilesets",
                         [self.in_archive("gBattleBgMetatileSets", self.u16(at["gBattleBgMetatilePairs"] + 4 * metatiles))],
                         self.in_archive("gBattleBgPalettes", self.u8(at["gBattleBgPaletteNumbers"] + palette)), anims)

    def add_map(self, parts, tilesets, metatiles, palette, anims):
        banks = self.banks_of(self.u16(a) for start in metatiles for a in range(start, self.end_of(start) - 1, 2))
        for i, part in enumerate(parts):
            if part != NO_TILE_PART:
                self.add(self.in_archive(tilesets, part), palette, {tile - i * PART_TILES: bank for tile, bank in banks.items()})
        anim = self.u32(self.addresses["gMapTileAnims"] + 4 * anims)
        while anim:                 # a list of struct MapAnimEntry
            flags, frame = self.u32(anim), self.u32(anim + 4)
            first, last = flags >> 10 & 0x3FF, 0
            while frame and not last:
                self.add(self.in_archive("gMapAnimTiles", self.u16(frame)), palette, {tile - first: bank for tile, bank in banks.items()})
                last, frame = self.u16(frame + 2) & FRAME_LAST, frame + 4
            anim = 0 if flags & ANIM_LAST else anim + 8

    @staticmethod
    def banks_of(entries):
        """The palette that most of these entries of a tilemap have for each tile."""
        counts = {}
        for entry in entries:
            counts.setdefault(entry & 0x3FF, Counter())[entry >> 12] += 1
        return {tile: count.most_common(1)[0][0] for tile, count in counts.items()}

    def add_screens(self):
        for name, (palette, maps) in SCREENS.items():
            if name not in self.addresses or palette not in self.addresses:
                continue
            entries = []
            for address, symbol in self.symbols:
                if re.match(maps, symbol.name) and symbol.form in ("tilemap", "tilemap.packed"):
                    data = self.bytes_from(address)
                    data = pack.unpack(data)[0] if symbol.form == "tilemap.packed" else data[:symbol.size]
                    entries += struct.unpack(f"<{len(data) // 2}H", data[:len(data) & ~1])
            banks = self.banks_of(entries)
            self.add(self.addresses[name], self.addresses[palette], banks)
            for language in LANGUAGES if name in WORDS else []:
                self.add(self.addresses[name + language], self.addresses[palette], {tile - WORDS[name]: bank for tile, bank in banks.items()})

    def add_namesakes(self):
        for address, symbol in self.symbols:
            if symbol.form not in ("tiles", "tiles.packed"):
                continue
            palette = re.sub(r"Tiles\d*$", "Palette", symbol.name)
            if palette in self.addresses:
                self.add(address, self.addresses[palette], {})
