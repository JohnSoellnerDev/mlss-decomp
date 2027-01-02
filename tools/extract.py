#!/usr/bin/env python3
"""Takes the data out of baserom.gba and writes it to data/ as sources: tables as rows of numbers and names, scripts and
texts as text, songs as scores, samples as WAV files, tiles as pictures, palettes as lists of colors, sprites as JSON and maps
as binary files. configure.py runs it when it has to be done again.

config/units.txt says which files there are (`START END data/NAME SECTION`), config/symbols.txt what lies in them: a
symbol has the type of its declaration in the C++ or C source, or what its `as=` says:

  tiles, palette, sprite    a picture (tools/gfx.py), a list of colors (tools/palettes.py), the cells and animations of a
                            sprite (tools/sprites.py), which the build turns back
  map, metatiles, tilemap   a binary file
  tiles.packed ...          the same, but packed in the ROM (tools/pack.py)
  text, messages            strings (tools/texts.py), messages begin with the size of their box
  script.field ...          scripts (tools/scripts.py)
  offsets                   the distances of other symbols from the table
  sample, song              a sound file (tools/samples.py) and a score (tools/songs.py), which the build turns back
  song.m4a                  a song of Nintendo's sound driver: its tracks, and the header behind them (tools/m4a_songs.py)
  sensors                   the parameters of the enemies and what they watch (tools/sensor_records.py)
  room.objs, room.zones,    what the headers in gRoomObjLists, gRoomZoneTables and gRoomBlockTables belong to
  room.blocks               (room_lines)
  u16, name:u8,to:ptr ...   the type of an entry, where no source declares one (datatypes.parse_type)

Pointers are followed: what the pointers of a typed table point to has a type, too, and gets a name from the table
(`gTable_3_field` is what the field of entry 3 points to). In the files every address is a name, so all of it can move."""
import bisect
import functools
import os
import re
import struct
import sys
from collections import Counter
from concurrent.futures import ProcessPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import constants  # noqa: E402
import gfx  # noqa: E402
import m4a_songs  # noqa: E402
import pack  # noqa: E402
import palettes  # noqa: E402
import parts  # noqa: E402
import samples  # noqa: E402
import scripts  # noqa: E402
import sensor_records  # noqa: E402
import songs  # noqa: E402
import sprites  # noqa: E402
import texts  # noqa: E402
from datatypes import declared_types, flatten, included_tables, parse_type, structures_in  # noqa: E402
from initializers import MEANINGS, WIDTH, Initializer, type_text  # noqa: E402
from symbols import load_programs  # noqa: E402
from tile_colors import NO_LAYOUT, Tables as TileTables, TileColors  # noqa: E402

# kind -> what it is called in data/ and, as it is in the ROM, in build/assets/
FILES = {"map": ("map", "map"), "metatiles": ("metatiles", "metatiles"), "tilemap": ("tilemap", "tilemap"), "tiles": ("png", "4bpp"),
         "palette": ("pal", "palette"), "sprite": ("sprite.json", "cells"), "sample": ("wav", "sample"), "song": ("song.txt", "song")}
PACKED = {f"{kind}.packed": kind for kind in ("tiles", "palette", "tilemap")}
BINARY = {*FILES, *PACKED}
TEXTS = {"text": False, "messages": True}  # kind -> whether each begins with the size of its box
# The lists of a room lie before their header, which says how far back each begins. kind -> table of the headers,
# what a header consists of, and the lists
ROOM_LISTS = {
    "room.objs": ("gRoomObjLists", "counts:x16,sprites:u16,palettes:u16,objs:u16", {
        "sprites": "u16", "palettes": "u16",
        "objs": "cellX:u8,cellY:u8,cellZ:u8,offsetX:u8,offsetY:u8,spriteKind:u8,spriteExtra:u8,defaultRecord:u8,"
                "startScript:ptr,meetScript:ptr,flags:x32"}),
    "room.zones": ("gRoomZoneTables", "enterScript:ptr,count:u8,zones:u16", {
        "zones": "cellX:u8,cellY:u8,width:u8,depth:u8,z:u8,height:u8,trigger:u8,script:ptr"}),
    "room.blocks": ("gRoomBlockTables", "count:u8,first:u16,blocks:u16", {
        "blocks": "kind:u8,cellX:u8,cellY:u8,cellZ:u8,offsets:u8[2],drops:u8[2]"}),
}
# What the numbers in these lists mean (tools/constants.py)
ROOM_MEANINGS = {"cellZ": "DEF_HAS_TILE_MAP*|+", "spriteKind": "NO_DEF_SPRITE_KIND", "spriteExtra": "NO_DEF_SPRITE_EXTRA",
                 "flags": "FieldObjType<<19|Shadow<<16|ObjTrigger<<1|ObjDefFlag*", "trigger": "ZoneTrigger", "kind": "BlockKind*"}
# The long files that become lists of short ones: their folder, and what the list begins with
SPLIT = {
    "data/scripts/field_scripts": ("field", ["The scripts of the field in ROM order, a file for what belongs to one place and follows one another."]),
    "data/scripts/battle_scripts": ("battle", ["The scripts of the battles in ROM order, a file for each enemy and the battles between them."]),
    "data/text/field_message_texts": ("field_messages", ["The messages of the field in ROM order. A file has those that belong to one place, in one language;",
                                                         "the numbers are their rows in gFieldMessages (data/text/field_messages.s)."]),
}
# data/README.md: ending -> what such a file is, and the tool that knows it. The first ending that fits a file counts
ENDINGS = {
    ".wav": ("a sample, 8-bit mono", "samples.py"),
    ".song.txt": ("a song of the main game as a score", "songs.py"),
    ".png": ("tiles as an indexed picture", "gfx.py"),
    ".pal": ("a palette, JASC-PAL", "palettes.py"),
    ".sprite.json": ("the cells and animations of a sprite", "sprites.py"),
    ".script": ("scripts, one command per line", "scripts.py"),
    ".txt": ("texts and messages", "texts.py"),
    ".inc": ("the rows of the tables in the source files", "initializers.py"),
    ".s": ("tables, lists and the songs of Mario Bros. as assembly", "extract.py"),
    ".map": ("a layer of a room, binary", "tiled_map.py"),
    ".metatiles": ("blocks of 2x2 tiles, binary", "maps.py"),
    ".tilemap": ("a screen made of tiles, binary", "pack.py"),
    ".ld": ("names for the linker", "extract.py"),
}
README = """# The data of the game

`tools/extract.py` wrote this folder from your `baserom.gba`. It is the game's, so it is never committed. Except for
this file and the `.ld` files, you can change everything here: `tools/bin/ninja` builds it into `mlss.gba`.

| Ending | Files | Contents | Tool |
|---|---|---|---|
{rows}

The pictures in `graphics/*_obj_tiles/` look cut up because the ROM has each sprite as small pieces, one after the other:
`tools/preview_sprite.py` and `tools/preview_all.py` put them together.

Some commands to start with, from the root of the repository:

```sh
python3 tools/preview_all.py previews/                                                 # all songs, sprites and maps to hear and see
python3 tools/songs.py to-midi data/sound/songs/gMusic10Battle.song.txt battle.mid     # or to-wav ... battle.wav
python3 tools/preview_sprite.py --sprite gMarioAnims --sheet mario.png --gif mario.gif --scale 4
python3 tools/render_map.py --list                                                     # the numbers of the rooms
python3 tools/render_map.py 40 town.png --objects --zones --blocks
python3 tools/tiled_map.py export 40 town/                                             # town/room_040.tmx, for Tiled
python3 tools/tiled_map.py import town/room_040.tmx changed/                           # and back into files for data/
```

[docs/data_formats.md](../docs/data_formats.md) explains the formats and how to edit them.
"""
KINDS = {*BINARY, *TEXTS, *ROOM_LISTS, "offsets", "sensors", "song.m4a", *(f"script.{name}" for name in scripts.LANGUAGES)}
DIRECTIVES = {1: ".byte", 2: ".2byte", 4: ".4byte"}
NO_ADDRESS = 0, 0xFFFFFFFF


class Block:
    """What lies between two starts: of a kind, or with a type, or (neither) just bytes."""

    def __init__(self, start, end, kind=None, type_=None):
        self.start, self.end, self.kind, self.type = start, end, kind, type_


class Extractor:
    def __init__(self, program):
        self.program, self.base = program, program.base
        included = included_tables(program)
        self.paths = {os.path.splitext(source)[0][4:]: source for source in included}  # by unit
        self.sources = {unit: included[source] for unit, source in self.paths.items()}
        self.files = [d for d in self.program.unit_data if d[2].startswith("data/") or d[2] in self.sources]
        with open(os.path.join(ROOT, "baserom.gba"), "rb") as f:
            self.rom = f.read()
        self.symbols = {a: s for a, s in sorted(self.program.syms.items()) if s.kind == "data" and self.file_of(a)}
        self.names = {a: s.name for a, s in self.symbols.items()}
        self.ram = sorted(a for a, s in self.program.syms.items() if s.kind == "ram")
        self.languages = {}
        self.colors = TileColors(program, self.rom).colors

    def file_of(self, address):
        i = bisect.bisect_right(self.files, address, key=lambda d: d[0]) - 1
        return self.files[i] if i >= 0 and address < self.files[i][1] else None

    def is_in_source(self, address):
        """Whether the source of a unit defines what lies there."""
        file = self.file_of(address)
        return file is not None and file[2] in self.sources

    def bytes(self, start, end):
        return self.rom[start - self.base:end - self.base]

    def word(self, address):
        return struct.unpack_from("<I", self.rom, address - self.base)[0]

    # ---- what lies where

    def find_blocks(self):
        """Splits the files into blocks. A pointer can point into the middle of what seemed to be one table, which is
        shorter then and has fewer pointers, so this is repeated until nothing changes."""
        self.types, self.words = declared_types(self.program, {s.name for s in self.symbols.values()})
        roots, kinds, self.single, self.spans = {}, {}, set(), []
        rest = set()  # what follows a symbol that has a size
        for address, s in self.symbols.items():
            if s.form in KINDS:
                kinds[address] = s.form
                end = address + (s.size or 0) + 3 & ~3
                if s.form in {*BINARY, "offsets"} and s.size and self.file_of(end) and not any(a in self.symbols for a in range(address + s.size, end + 1)):
                    rest.add(end)
                continue
            t = parse_type(s.form) if s.form else self.types.get(s.name)
            if t is None:
                continue
            if t.target.kind == "array" and not s.form:
                t = t.target.of
            elif not s.form:
                self.single.add(address)
            roots[address] = t
            if s.size and (s.form or self.is_in_source(address)):  # strings can follow
                self.spans.append((address, address + s.size, t.size))
                rest |= {address + s.size} if self.file_of(address + s.size) else set()
        fixed = sorted({a for a in {*self.symbols, *rest} if not self.span_of(a)} | {d[0] for d in self.files})
        starts = fixed
        while True:
            found, self.pointers = self.follow_pointers(roots, kinds, starts)
            new = sorted({*fixed, *found})
            if new == starts:
                break
            starts = new
        self.found_types = found
        self.blocks = []
        for i, start in enumerate(starts):
            file_end = self.file_of(start)[1]
            end = min(starts[i + 1], file_end) if i + 1 < len(starts) else file_end
            self.blocks.append(Block(start, end, kinds.get(start), found.get(start)))

    def follow_pointers(self, roots, kinds, starts):
        """The types of everything that can be reached from the tables: address -> type, and the pointers in them:
        (address of the block, entry, field, target)."""
        found, pointers, work, starts = dict(roots), [], sorted(roots), list(starts)
        for start in work:
            i = bisect.bisect_right(starts, start)
            end = min(starts[i] if i < len(starts) else self.program.end, self.file_of(start)[1])
            for entry, value, target in self.addresses(start, end, found[start]):
                pointers.append((start, entry, value.name, target))
                i = bisect.bisect_right(starts, target) - 1
                if target in found or not self.file_of(target) or starts[i] in kinds or self.span_of(target):
                    continue
                t = value.type.to.target
                t = t.of if t.kind == "array" else value.type.to
                if t.target.kind not in ("function", "void", "forward", None) and t.size and not is_text(t):
                    found[target] = t
                    work.append(target)
                    if starts[i] != target:
                        bisect.insort(starts, target)
        return found, pointers

    def addresses(self, start, end, t):
        """(entry, value, target) for the addresses in the table of this type, up to a number that cannot be one."""
        values = [v for v in self.values(t) if v.kind == "pointer"]
        if not values:
            return
        entries = 1 if start in self.single else (end - start) // t.size
        if not entries:  # an array at the end of the structure is shorter here
            entries, values = 1, [v for v in values if start + v.offset + v.size <= end]
        for entry in range(entries):
            row = [(v, self.word(start + entry * t.size + v.offset)) for v in values]
            if not all(target in NO_ADDRESS or self.is_address(target) for _, target in row):
                return
            yield from ((entry, v, target) for v, target in row if target not in NO_ADDRESS)

    def span_of(self, address):
        """The table (start, end, size of an entry) that has this address in its middle, or None: a table that symbols.txt
        gives a type and a size stays one piece."""
        return next((s for s in self.spans if s[0] < address < s[1]), None)

    @functools.lru_cache(None)
    def values(self, t):
        return flatten(t)

    def is_address(self, value):
        return 0x02000000 <= value < 0x02040000 or 0x03000000 <= value < 0x03008000 or self.program.start <= value < self.program.end

    # ---- names

    def find_names(self):
        """Names for what only a pointer or a script refers to."""
        block_starts = [b.start for b in self.blocks]
        block_at = lambda address: self.blocks[bisect.bisect_right(block_starts, address) - 1]
        taken = set(self.names.values())
        by_block = {}
        for start, *pointer in self.pointers:
            by_block.setdefault(start, []).append(pointer)

        def add(address, name):
            if address not in self.names:
                self.names[address] = name if name not in taken else f"{name}_{address:08X}"
                taken.add(self.names[address])

        def name_by_place(target):
            """True if the place has a name for itself: an entry of a large table, a part of a binary file."""
            if self.is_in_source(target) and target != block_at(target).start:
                return True  # C++ has no names for places in a table
            span, block = self.span_of(target), block_at(target)
            if span and (target - span[0]) % span[2] == 0:
                add(target, f"{self.names[span[0]]}_{(target - span[0]) // span[2]}")
            elif block.kind == "sprite" and f"{self.names[block.start]}Set" not in taken:
                add(target, f"{self.names[block.start]}Set")
            return target in self.names or block.kind in BINARY

        for block in self.blocks:
            if block.kind == "song.m4a":
                self.name_song(block, add)
        work = [b.start for b in self.blocks if b.start in self.names]
        for start in work:
            for entry, field, target in by_block.get(start, []):
                if not self.file_of(target) or name_by_place(target):
                    continue
                add(target, self.names[start] + ("" if start in self.single else f"_{entry}") + ("" if field == "value" else f"_{field}"))
                if target == block_at(target).start:
                    work.append(target)
        places = set()
        for block in self.blocks:
            if block.kind == "offsets":
                for entry, target in enumerate(self.offsets(block)):
                    add(target, f"{self.names[block.start]}_{entry}")
            elif block.kind in ROOM_LISTS:
                block.parts = list(self.room_parts(block))
                places |= {n for _, _, rows in block.parts for row in rows for v, n in row if v.kind == "pointer" and self.file_of(n)}
            elif block.kind and block.kind.startswith("script."):
                block.commands = list(self.commands(block))
                places |= {n for c in block.commands for kind, n in c.arguments if kind == "address" and self.file_of(n)}
        named, counts = sorted(self.symbols), {}
        for target in sorted(places - set(self.names)):  # the places in a script are numbered
            if not name_by_place(target):
                before = named[bisect.bisect_right(named, target) - 1]
                counts[before] = counts.get(before, 0) + 1
                add(target, f"{self.names[before]}_{counts[before]}")

    def offsets(self, block):
        return [block.start + self.word(a) for a in range(block.start, block.end - 3, 4)]

    def name_song(self, block, add):
        """Finds the addresses in the song, block.pointers, and names what they point to."""
        data, name = self.bytes(block.start, block.end), self.names[block.start]
        tracks = next(n for n in range(1, 17) if data[-8 - 4 * n] == n and self.word(block.end - 4 * n) == block.start)
        header = block.end - 8 - 4 * tracks
        starts = [self.word(a) for a in range(header + 8, block.end, 4)]
        for n, address in enumerate(starts[1:], 2):
            add(address, f"{name}_track{n}")
        add(header, f"{name}_header")
        block.header, block.commands = header, list(m4a_songs.commands(data[:header - block.start]))
        block.pointers = [block.start + c.address for c in block.commands if c.address is not None]
        counts = {}
        for target in sorted({self.word(a) for a in block.pointers}):
            track = starts[bisect.bisect_right(starts, target) - 1]
            counts[track] = counts.get(track, 0) + 1
            add(target, f"{self.names[track]}_{counts[track]}")

    def room_parts(self, block):
        """The lists of the rooms and their headers: (address, name of the list or None, rows of (value, number))."""
        table, header_type, lists = ROOM_LISTS[block.kind]
        table = next(b for b in self.blocks if self.names.get(b.start) == table)
        header_values = flatten(parse_type(header_type))
        read = lambda pos, values: [(v, int.from_bytes(self.bytes(pos + v.offset, pos + v.offset + v.size), "little")) for v in values]
        pos = block.start
        for address in sorted({self.word(a) for a in range(table.start, table.end, 4)}):
            header = read(address, header_values)
            if block.kind != "room.objs" and not dict((v.name, number) for v, number in header)["count"]:  # the way back is missing
                header.pop()
            places = [(address - number, v.name) for v, number in header if v.name in lists]
            for (start, name), end in zip(places, [p[0] for p in places[1:]] + [address]):
                if start != pos:
                    sys.exit(f"{pos:08X}: nothing refers to this")
                t = parse_type(lists[name])
                yield start, name, [read(a, flatten(t)) for a in range(start, end, t.size)]
                pos = end
            if address != pos:
                sys.exit(f"{pos:08X}: nothing refers to this")
            yield address, None, [header]
            pos = address + sum(v.size for v, _ in header)
        if pos + 3 & ~3 != block.end + 3 & ~3:
            sys.exit(f"{pos:08X}: nothing refers to this")

    def commands(self, block):
        name = block.kind.split(".")[1]
        language = self.languages.setdefault(name, scripts.Language(name, self.rom, self.program.syms))
        pos = block.start
        while pos < block.end:
            command = scripts.decode(language, self.rom, pos, self.base)
            if command is None:
                sys.exit(f"{pos:08X}: no command of the {name} scripts")
            yield command
            pos = command.end

    def reference(self, value):
        """An address as the assembler gets it: a name, and the distance from it."""
        if value in NO_ADDRESS:
            return str(value) if value == 0 else f"0x{value:X}"
        if self.file_of(value):
            i = bisect.bisect_right(self.sorted_names, value) - 1
            base, name = self.sorted_names[i], self.names[self.sorted_names[i]]
        elif not self.program.start <= value < self.program.end:
            i = bisect.bisect_right(self.ram, value) - 1
            base = self.ram[i] if i >= 0 else value
            name = self.program.syms[base].name if i >= 0 else f"0x{value:X}"
        else:
            base = value
            s = self.program.syms.get(value & ~1 if value & 1 else value)
            if s is None or (s.kind == "thumb") != bool(value & 1):
                return f"0x{value:X}"
            name = s.name
        return f"{name}+{value - base}" if value != base else name

    # ---- writing

    def write(self):
        """Writes the files of the program and returns their names."""
        self.find_blocks()
        self.find_names()
        self.sorted_names = sorted(self.names)
        self.written = set()
        # what is not in symbols.txt, for the expected objects
        self.save(f"data/{self.program.name}.ld", "".join(f"PROVIDE({n} = 0x{a:08X});\n" for a, n in sorted(self.names.items()) if a not in self.symbols))
        for unit in self.sources:
            self.write_unit(unit)
        for name in dict.fromkeys(d[2] for d in self.files if d[2] not in self.sources):
            sections = [(section, [b for b in self.blocks if start <= b.start < end]) for start, end, _, section in self.program.data_of(name)]
            kinds = {b.kind for _, blocks in sections for b in blocks}
            if kinds <= set(TEXTS):
                self.save_text(name, ".txt", self.text_lines(sections[0][1]))
            elif all(k and k.startswith("script.") for k in kinds):
                self.save_text(name, f".{kinds.pop().split('.')[1]}.script", self.script_lines(sections[0][1]))
            else:
                lines, self.macros = [], set()
                for section, blocks in sections:
                    lines.append(f"\t.section {section}\n")
                    # a section that follows the strings of a unit at an odd address cannot be aligned
                    self.alignment = blocks[0].start & -blocks[0].start
                    if any(b.kind == "song.m4a" for b in blocks):
                        self.save(name + ".inc", m4a_songs.definitions())
                        lines.append(f"\t.include \"{name}.inc\"\n")
                    for block in blocks:
                        lines += ["\n" + self.align(block.start), *self.block_lines(block, name)]
                self.save(name + ".s", "".join(lines).encode("latin-1"))
        return self.written

    def save(self, name, data):
        self.written.add(name)
        write_file(name, data)

    def save_text(self, name, ending, lines):
        """Scripts or texts, lines being (address, text). A long file becomes a list of short ones (tools/parts.py)."""
        if name not in SPLIT:
            self.save(name + ending, "".join(text for _, text in lines))
            return
        folder, head = SPLIT[name]
        files = self.message_files() if ending == ".txt" else self.script_files(name, parts.fighter_of if ".battle" in ending else parts.place_of)
        starts, pieces = [start for start, _, _ in files], [[] for _ in files]
        for address, text in lines:
            pieces[bisect.bisect_right(starts, address) - 1].append(text)
        listed = [f"# {line}\n" for line in head]
        for (_, file, what), piece in zip(files, pieces):
            self.save(f"{os.path.dirname(name)}/{folder}/{file}{ending}", "".join(piece).lstrip("\n"))
            listed.append(f"\n# {what}\n{parts.INCLUDE}{folder}/{file}{ending}\n")
        self.save(name + ending, "".join(listed))

    def script_files(self, name, file_of):
        """(address, file, what is in it) for the scripts of a unit."""
        addresses = {self.names[a]: a for start, end, _, _ in self.program.data_of(name) for a in self.symbols if start <= a < end}
        return [(addresses[own[0]], file, ", ".join(own[:4]) + (f" ... {own[-1]}" if len(own) > 4 else ""))
                for file, own in parts.divide(addresses, file_of)]

    def message_files(self):
        """The same for the messages of the field. They lie in a few groups, each in one language after the other. A message
        belongs to the place whose script is the first one to show it."""
        table = next(b for b in self.blocks if self.names.get(b.start) == "gFieldMessages")
        languages = [v.name for v in self.values(table.type)]
        end_of_table = table.start + self.symbols[table.start].size  # names in its middle make it several blocks
        size, place, places = table.type.size, None, {}
        for block in self.blocks:
            if block.kind == "script.field" and self.file_of(block.start)[2] in SPLIT:
                for command in block.commands:
                    if command.start in self.symbols:
                        place = parts.place_of(self.names[command.start])
                    for kind, n in command.arguments:
                        if kind == "address" and table.start <= n < end_of_table:
                            places.setdefault((n - table.start) // size, place)
        rows_ = [[self.word(a) for a in range(row, row + size, 4)] for row in range(table.start, end_of_table, size)]
        lies_behind = lambda row: all(a < b for a, b in zip(rows_[row - 1], rows_[row])) and rows_[row - 1][1] > rows_[row][0]
        groups = [row for row in range(1, len(rows_)) if not lies_behind(row)]
        runs = []
        for first, end in zip([0, *groups], [*groups, len(rows_)]):
            runs += [(place or "system", first + a, first + b) for place, a, b in parts.smooth([places.get(row) for row in range(first, end)])]
        files = zip(parts.numbered(place for place, _, _ in runs), runs)
        return sorted((rows_[first][i], f"{language}/{file}", f"{self.names[table.start]} {first} to {end - 1}")
                      for file, (_, first, end) in files for i, language in enumerate(languages))

    def write_unit(self, unit):
        """The data that the source of a unit defines: for each table NAME the file NAME.inc with its values, and, if the
        source includes it, NAME_refs.inc with what comes before the table: what it points to, and declarations."""
        source, addresses = self.paths[unit], {name: a for a, name in self.names.items()}
        tables = [n for n in self.sources[unit] if not n.endswith("_refs")]
        missing = [n for n in tables if n not in addresses]
        if missing:
            sys.exit(f"{source}: {missing[0]} is not in config/symbols.txt")
        blocks, before = {}, []  # table -> its block and the ones in front of it that have no name in the source
        for block in [b for start, end, _, _ in self.program.data_of(unit) for b in self.blocks if start <= b.start < end]:
            name = self.names.get(block.start)
            if name in tables:
                blocks[name], before = (block, before), []
            elif (block.type or block.kind) and block.start not in self.symbols:  # else the source has its value
                before.append(block)
        if before:
            self.problem(f"{source}: no table comes after {self.names.get(before[0].start)}")
        defined = set()
        for name in tables:
            block, before = blocks[name]
            section = self.file_of(block.start)[3]
            defined |= {self.names[b.start] for b in before}
            declared, references = {}, lambda value, t: self.reference_in_source(value, t, name, self.words[source, name] | defined, declared)
            definitions = [f"{'const ' * (section == '.rodata')}{self.type_text(b.type, self.names[b.start] + '[]')} = {{\n"
                           f"{''.join(self.initializer(b, references))}}};\n\n" for b in before]
            values = self.initializer(block, references)
            head = [f"extern {text};\n" for text in declared.values()]
            if (head or definitions) and f"{name}_refs" not in self.sources[unit]:
                self.problem(f"{source}: {name}: #include \"data/{unit}/{name}_refs.inc\" before it")
            self.save(f"data/{unit}/{name}.inc", "".join(values))
            if f"{name}_refs" in self.sources[unit]:
                self.save(f"data/{unit}/{name}_refs.inc", "".join(head + ["\n"] * bool(head and definitions) + definitions))
            defined.add(name)

    problem = staticmethod(sys.exit)

    def type_text(self, t, inner=""):
        return type_text(t, inner, tags=self.program.name != "mlss")  # its tables are in C

    def initializer(self, block, references):
        t = block.type
        if t is None:
            sys.exit(f"{self.names.get(block.start)}: no type")
        count = None if block.start in self.single else (block.end - block.start) // t.size
        try:
            return Initializer(self.bytes(block.start, block.start + (count or 1) * t.size), references).rows(self.names[block.start], t, count)
        except ValueError as e:
            self.problem(f"{self.names[block.start]}: {e}")
            return []

    def reference_in_source(self, value, t, table, known, declared):
        """An address as C++ writes it. What the source does not know up to there goes to `declared`: name -> declaration."""
        if value == 0:
            return "0"
        wanted = self.type_text(t)
        if t.target.kind == "pointer" and is_text(t.target.to):
            return '"' + self.bytes(value, self.rom.index(0, value - self.base) + self.base).decode("ascii") + '"'
        if value in NO_ADDRESS or not self.is_address(value):
            return f"({wanted})0x{value:X}"
        text, _, distance = self.reference(value).partition("+")
        if text.startswith("0x"):
            return f"({wanted}){text}"
        symbol = self.program.syms.get(value & ~1 if value & 1 else value)
        if symbol and symbol.is_func:
            if text not in known:
                self.problem(f"{table} refers to {text}, which its source does not declare")
            return text
        base = value - int(distance or 0)
        kind = self.types.get(text) or self.found_types.get(base)
        if text not in known:
            kind = kind or parse_type("u8")
            element = kind.target.of if kind.target.kind == "array" else kind
            declared[text] = self.type_text(element, text + "[]")
            is_array = True
        else:
            is_array = base in self.found_types and text not in self.types or kind is not None and kind.target.kind == "array"
            element = kind.target.of if kind is not None and is_array and kind.target.kind == "array" else kind
        place = text if is_array else "&" + text
        behind = t.target.to if t.target.kind == "pointer" else None
        # into the arrays in an entry, as far as what the pointer points to
        inner, entry, rest = element, place, int(distance or 0)
        while is_array and behind is not None and inner.target.kind == "array" and type_text(inner) != type_text(behind):
            number, rest = divmod(rest, inner.size)
            inner, entry = inner.target.of, f"{entry}[{number}]"
        if entry != place and type_text(inner) == type_text(behind) and rest % inner.size == 0:
            return f"{entry} + {rest // inner.size}" if rest else entry
        same = behind is not None and element is not None and type_text(behind) in (type_text(element), "void")
        if distance and same and int(distance) % element.size == 0:
            return f"{place} + {int(distance) // element.size}"
        if distance:
            address = f"(u8 *){place} + {distance}"
            return address if wanted == "u8 *" else f"({wanted})({address})"
        return place if same else f"({wanted}){place}"

    def align(self, address):
        for power in 2, 1:
            if address % (1 << power) == 0 and self.alignment >= 1 << power:
                return f"\t.align {power}, 0\n"
        return ""

    def label(self, address):
        name = self.names.get(address)
        return f"\t.global {name}\n{name}:\n" if name else ""

    def labels_in(self, start, end):
        i, j = bisect.bisect_left(self.sorted_names, start), bisect.bisect_left(self.sorted_names, end)
        return self.sorted_names[i:j]

    def strings(self, block):
        """(address, text) of the strings of a block."""
        pos = block.start + (-block.start & 3)
        places = [a for a in self.labels_in(block.start, block.end)] + [block.end]
        while pos < block.end:
            end = places[bisect.bisect_right(places, pos)]
            text, stop = texts.decode(self.rom, pos - self.base, end - self.base, TEXTS[block.kind])
            if stop > end - self.base:
                sys.exit(f"{end:08X}: {self.names.get(end)} is in the middle of a text")
            yield pos, text
            pos = self.base + stop + (-stop & 3)

    def text_lines(self, blocks):
        for block in blocks:
            for address, text in self.strings(block):
                head, _, body = text.partition("\n")
                yield address, f"@{self.names.get(address, '')} {head}".rstrip() + f"\n{body}\n"

    def script_lines(self, blocks):
        for block in blocks:
            language = self.languages[block.kind.split(".")[1]]
            for command in block.commands:
                if command.start in self.names:
                    yield command.start, "\n" * (command.start in self.symbols) + f"{self.names[command.start]}:\n"
                yield command.start, scripts.write(language, command, self.reference) + "\n"

    def block_lines(self, block, file):
        if block.kind in BINARY:
            yield from self.binary_lines(block, file)
        elif block.kind in TEXTS:
            for address, text in self.strings(block):
                data = texts.encode(text.partition("\n")[2])
                yield self.align(address) + self.label(address) + f"\t.asciz \"{escape(data)}\"\n"
                if self.alignment < 4 and (len(data) + 1) % 4:
                    yield f"\t.zero {-(len(data) + 1) % 4}\n"
        elif block.kind == "offsets":
            yield self.label(block.start)
            for target in self.offsets(block):
                yield f"\t.4byte {self.names[target]} - {self.names[block.start]}\n"
        elif block.kind in ROOM_LISTS:
            yield from self.room_lines(block)
        elif block.kind == "song.m4a":
            yield from self.song_lines(block)
        elif block.kind == "sensors":
            yield from self.sensor_lines(block)
        elif self.map_change(block):
            yield from self.rect_lines(block)
        elif block.type and is_bit_fields(block.type.target):
            yield from self.bit_field_lines(block)
        elif block.type and is_grid(block.type.target):
            yield from self.grid_lines(block)
        elif block.type:
            yield from self.table_lines(block)
        else:
            yield self.label(block.start)
            yield from self.byte_lines(block.start, block.end)

    def binary_lines(self, block, file):
        """The bytes go to a file of their own. A name in the middle splits what is included, not the file, apart from the
        set of a sprite: its two halves are two files, so that they can grow."""
        data, kind = self.bytes(block.start, block.end), PACKED.get(block.kind, block.kind)
        end, how = len(data), ""
        if block.kind in PACKED:
            data, end, how = pack.unpack(data)
        name, built = f"{file}/{self.names[block.start]}", FILES[kind][1] + how
        places = self.labels_in(block.start, block.end)
        if kind == "sprite":
            sprite, header, end = sprites.decode(data)
            self.save(f"{name}.{FILES[kind][0]}", sprites.to_text(sprite))
            if places != [block.start, block.start + header]:
                sys.exit(f"{block.start:08X}: a sprite has two names, its own and that of its header")
            pieces = [("cells", ""), ("anims", "")]
        else:
            self.save(f"{name}.{FILES[kind][0]}", self.readable(block.start, kind, data))
            pieces = [(built, "" if len(places) == 1 else f", {start - block.start}" + (f", {stop - start}" if stop else ""))
                      for start, stop in zip(places, places[1:] + [None])]
        if built != FILES[kind][0]:
            name = name.replace("data", "build/assets", 1)
        for start, (built, part) in zip(places, pieces):
            yield self.label(start) + f"\t.incbin \"{name}.{built}\"{part}\n"
        yield from self.byte_lines(block.start + end, block.end)

    def readable(self, address, kind, data):
        """What the file in data/ has for these bytes."""
        if kind == "tiles":
            colors = self.colors.get(address)
            if colors is None:
                return gfx.decode(data, 4)
            block = self.blocks[bisect.bisect_right(self.blocks, colors.palette, key=lambda b: b.start) - 1]
            count = min((block.end - colors.palette) // 32, 16)  # how many palettes follow there
            banks = [colors.banks.get(tile, 0) for tile in range(len(data) // 32)]
            palette = palettes.rgb(self.bytes(colors.palette, colors.palette + 32 * count))
            return gfx.decode(data, 4, palette, [bank if bank < count else 0 for bank in banks])
        if kind == "sample":
            return samples.decode(data, samples.is_signed(self.file_of(address)[2]))
        return {"palette": palettes.decode, "song": lambda song: songs.decode(song, self.names[address])}.get(kind, bytes)(data)

    def song_lines(self, block):
        """The tracks with a command in each line, and the header. The file that has the songs includes the names."""
        pos = block.start
        for command in block.commands:
            yield self.label(pos) + f"\t.byte {command.text}\n"
            if command.address is not None:
                yield f"\t.4byte {self.reference(self.word(block.start + command.address))}\n"
            pos = block.start + command.end
        yield self.align(block.header) + self.label(block.header)
        yield m4a_songs.header_line(self.bytes(block.header, block.header + 4))
        for address in range(block.header + 4, block.end, 4):
            yield f"\t.4byte {self.reference(self.word(address))}\n"

    def room_lines(self, block):
        """The names of the numbers, then the lists of each room and behind them their header, as the distance back to each
        list. Each list begins with what stands in its rows."""
        lists, lines = {}, []
        for address, name, entries in block.parts:
            if name:
                lists[name] = entries
                continue
            header = self.names[address]
            lines.append("\n")
            for name, entries_of_list in lists.items():
                lines.append(f"{header}_{name}:\n")
                if entries_of_list and len(entries_of_list[0]) > 1:
                    lines.append(f"\t@ {', '.join(v.name for v, _ in entries_of_list[0])}\n")
                for row in entries_of_list:
                    lines += rows([(v.size, self.room_number(block.kind, v, n)) for v, n in row])
            lines.append(self.label(address))
            lines += rows([(v.size, f"{header} - {header}_{v.name}" if v.name in lists else self.number(v, n)) for v, n in entries[0]])
            lists = {}
        names = constants.names(ROOM_MEANINGS.values())
        used = sorted(set(re.findall(r"\b[A-Z]\w+", "".join(lines))) & set(names), key=lambda name: (names[name], name))
        yield "".join(f"\t.set {name}, 0x{names[name]:X}\n" for name in used)
        yield from lines

    def room_number(self, kind, value, number):
        text = self.number(value, number)
        if value.name == "meetScript" and re.fullmatch(r"0x\w+", text) and number != 0xFFFFFFFF:  # of an enemy or a rock: FieldObjMeeting
            return f"{number & 0x3FF} | {number >> 10} << 10"
        named = constants.name(number, ROOM_MEANINGS.get(value.name))
        return text if named == str(number) else named

    def number(self, value, number):
        if value.kind == "pointer":
            return self.reference(number)
        return f"0x{number:0{value.size * 2}X}" if value.kind == "hexadecimal" else str(number)

    def table_lines(self, block):
        t, size, pos = block.type, block.type.size, block.start
        count = 1 if block.start in self.single else (block.end - block.start) // size
        values = self.values(t)
        if not count:  # an array at the end of the structure is shorter here
            size, count = block.end - block.start, 1
            values = [v for v in values if v.offset + v.size <= size]
        data = self.bytes(block.start, block.end)
        if size == 1 and re.fullmatch(rb"[\n\x20-\x7e\xa1-\xf9]{3,}\0+", data):
            yield self.label(pos) + f"\t.asciz \"{escape(data.rstrip(bytes(1)))}\"\n"
            return
        if len(values) > 1:
            fields = [f"{name}[{ft.target.count}]" if ft.target.kind == "array" else name for name, ft, _, _ in t.target.fields if name] \
                if t.target.kind == "struct" and not t.target.bases else [v.name for v in values]
            yield f"\t@ {type_name(t)}: {', '.join(fields)}\n"
        places = {*self.labels_in(block.start, block.end)}
        per_line = 1 if len(values) > 1 or values[0].kind == "pointer" else {1: 16, 2: 12, 4: 8}[size]
        line = []
        for entry in range(count):
            numbers = [int.from_bytes(self.bytes(pos + v.offset, pos + v.offset + v.size), "little", signed=is_signed(v)) for v in values]
            if any(v.kind == "pointer" and n not in NO_ADDRESS and not self.is_address(n) for v, n in zip(values, numbers)):
                break
            for v, n in zip(values, numbers):
                if pos + v.offset in places:
                    yield from rows(line)
                    yield self.label(pos + v.offset)
                    line = []
                line.append((v.size, self.number(v, n)))
            pos += size
            if len(line) >= per_line:
                yield from rows(line)
                line = []
        yield from rows(line)
        yield from self.byte_lines(pos, block.end)

    def sensor_lines(self, block):
        """Each record with a comment that says what it is, which the scripts know."""
        uses, script = [], None
        for b in self.blocks:
            if b.kind != "script.field":
                continue
            number = next(n for n, name in self.languages["field"].names.items() if name == sensor_records.COMMAND)
            for command in b.commands:
                script = self.names[command.start] if command.start in self.symbols else script
                if command.number == number:
                    uses.append((*(n for _, n in command.arguments[:3]), script))
        functions = next(b.start for b in self.blocks if self.names.get(b.start) == "gFieldBehaviors")
        function = lambda number: self.program.syms.get(self.word(functions + 4 * number) & ~1)
        behaviors = {b: function(b).name.removesuffix("_start") if function(b) else "nothing" for b, *_ in uses}
        names = {name for pair in sensor_records.STRUCTS.values() for name in pair} | set(sensor_records.REST.values())
        records = sensor_records.Records(structures_in(sensor_records.HEADERS, sorted(names)), uses, behaviors)
        places = self.labels_in(block.start, block.end)
        yield sensor_records.definitions()
        for start, end in zip(places, [*places[1:], block.end]):
            head, lines = records.lines(start, self.bytes(start, end))
            yield from ["\n", *head, self.label(start), *lines]

    def bit_field_lines(self, block):
        """A table of words with nothing but bit fields: a macro for each word, with the fields that are not 0."""
        t, name, fields = block.type.target, parts.snake_case(block.type.target.name), [f for f in block.type.target.fields if f[0]]
        meanings = [MEANINGS.get(f"{t.name}.{field}") for field, _, _, _ in fields]
        if name not in self.macros:
            self.macros.add(name)
            used = constants.names(filter(None, meanings))
            yield "".join(f"\t.set {constant}, {number}\n" for constant, number in sorted(used.items(), key=lambda c: (c[1], c[0])))
            yield f"\n\t.macro {name} {', '.join(f'{field}=0' for field, _, _, _ in fields)}\n"
            yield f"\t.4byte {' | '.join(f'({chr(92)}{field})' + f' << {at}' * bool(at) for field, _, at, _ in fields)}\n\t.endm\n\n"
        yield self.label(block.start)
        for number, pos in enumerate(range(block.start, block.end - 3, 4)):
            word = self.word(pos)
            values = [(field, constants.name(word >> at & (1 << size) - 1, meaning)) for (field, _, at, size), meaning in zip(fields, meanings)]
            text = f"\t{name} {', '.join(f'{field}={text}' for field, text in values if text != '0')}".rstrip()
            yield f"{text:<70} @ {number}\n"

    def grid_lines(self, block):
        """Rows of cells, each on one line however long it is."""
        columns = block.type.target.count
        what = self.maps_with_grid.get(block.start)
        if what:
            yield f"\t@ {columns} x {(block.end - block.start) // columns} cells, {what}\n"
        yield self.label(block.start)
        end = block.end - (block.end - block.start) % columns
        yield from number_rows(".byte", self.bytes(block.start, end), columns)
        yield from self.byte_lines(end, block.end)

    @functools.cached_property
    def maps_with_grid(self):
        """Address of a grid of collision tiles -> which maps have it, and the table with these tiles."""
        tables, found = TileTables(self.program, self.rom), {}
        for room, area in enumerate(tables.areas()):
            grid = tables.layouts_of(room)[3]
            if grid != NO_LAYOUT:
                found.setdefault(tables.in_archive("gCollisionGrids", grid), {}).setdefault(area.collisionTiles, []).append(room)
        return {address: "; ".join(f"numbers in gMapGridTiles_{table}: room {', '.join(map(str, rooms))}" for table, rooms in grids.items())
                for address, grids in found.items()}

    def map_change(self, block):
        """What the block is in gMapChanges: None or the size of a cell. The size of the rectangle has to fit."""
        m = re.fullmatch(r"gMapChanges_\d+_list_\d+_(rects\d|gridRect)", self.names.get(block.start, ""))
        if not m:
            return None
        size = 1 if m[1] == "gridRect" else 2
        *_, columns, rows = self.rect(block.start, size)
        end = block.start + 4 + columns * rows * size
        return size if columns * rows and end <= block.end else None

    def rect(self, address, size):
        """(x, y, columns, rows): a byte each, or in halfwords of two."""
        a, b, c, d = self.bytes(address, address + 4)
        return (a, b, c, d) if size == 1 else (b, a, d, c)

    def rect_lines(self, block):
        """A part of a map that changes: where it is, its size, and the new cells row by row."""
        size = self.map_change(block)
        x, y, columns, rows = self.rect(block.start, size)
        where = f".byte {x}, {y}, {columns}, {rows}" if size == 1 else f".2byte {x} << 8 | {y}, {columns} << 8 | {rows}"
        yield self.label(block.start) + f"\t{where}  @ x, y, columns, rows\n"
        end = block.start + 4 + columns * rows * size
        cells = self.bytes(block.start + 4, end)
        yield from number_rows(DIRECTIVES[size], cells if size == 1 else struct.unpack(f"<{columns * rows}H", cells), columns)
        yield from self.byte_lines(end, block.end)

    def byte_lines(self, start, end):
        """Bytes without a type. Zeros before an aligned address are left to the alignment."""
        data = self.bytes(start, end)
        if self.align(end) and len(data) < (4 if end % 4 == 0 else 2) and not any(data):
            return
        for i in range(0, len(data), 16):
            yield f"\t.byte {', '.join(map(str, data[i:i + 16]))}\n"


def is_text(t):
    """Whether a pointer to it is a string: `char`, unlike u8 and s8."""
    return t.target.name == "char"


def is_signed(value):
    return value.kind == "int" and value.type.signed


def is_bit_fields(t):
    """Whether it is a structure of one word with nothing but bit fields."""
    return t.kind == "struct" and t.size == 4 and not t.bases and len(t.fields) > 1 and all(size < 32 and size % 8 for _, _, _, size in t.fields)


def is_grid(t):
    return t.kind == "array" and t.of.size == 1 and t.of.target.kind == "int" and t.count > 8


def number_rows(directive, cells, columns):
    """One line for each row, the numbers under one another."""
    width = len(str(max(cells, default=0)))
    return [f"\t{directive} {', '.join(f'{n:{width}}' for n in cells[i:i + columns])}\n" for i in range(0, len(cells), columns)]


def type_name(t):
    return t.name or t.target.name or t.target.kind


def rows(values):
    """One line for the values, or more if they are many, with a directive for each run of the same size."""
    lines, last = [], None
    for size, text in values:
        fits = lines and len(lines[-1]) + len(text) < WIDTH
        if fits and size == last:
            lines[-1] += f", {text}"
        elif fits:
            lines[-1] += f"; {DIRECTIVES[size]} {text}"
        else:
            lines.append(f"\t{DIRECTIVES[size]} {text}")
        last = size
    return [line + "\n" for line in lines]


def escape(data):
    return "".join(chr(c) if 0x20 <= c < 0x7F and c not in b'"\\' else f"\\{c:03o}" for c in data)


def write_file(name, data):
    """Writes the file if it changes, so that only what needs it is built again."""
    data = data.encode() if isinstance(data, str) else data
    path = os.path.join(ROOT, name)
    if os.path.exists(path):
        with open(path, "rb") as f:
            if f.read() == data:
                return
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data)


def readme(names):
    """data/README.md: how many of these files there are of each kind, and what to do with them."""
    counts = Counter(next(ending for ending in ENDINGS if name.endswith(ending)) for name in names)
    return README.format(rows="\n".join(f"| `{ending}` | {counts[ending]:,} | {what} | `tools/{tool}` |" for ending, (what, tool) in ENDINGS.items()))


def write_program(number):
    return Extractor(load_programs()[number]).write()


def main():
    if os.path.exists(os.path.join(ROOT, "data/.stamp")):
        os.remove(os.path.join(ROOT, "data/.stamp"))  # data/ is not complete until this is through
    with ProcessPoolExecutor() as pool:
        written = set().union(*pool.map(write_program, range(len(load_programs()))))
    write_file("data/README.md", readme(written))
    written.add("data/README.md")
    for folder, _, files in os.walk(os.path.join(ROOT, "data")):  # of names that are gone
        for file in files:
            path = os.path.relpath(os.path.join(folder, file), ROOT)
            if path not in written:
                os.remove(os.path.join(ROOT, path))


if __name__ == "__main__":
    main()
