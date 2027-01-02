# Contributing

The code is complete: every function is C++ or C (or, where the original was, assembly), and the build gives the
original ROM. What is left is to make it read better, the way its developers would have written it: names,
types, comments, structure. This page says how to change something without breaking the match, and which
style the code follows.

## Ground rules

1. **Nothing of the game in the repository.** Never commit the ROM, extracted graphics, music or text, binary
   blobs, hex dumps of data or the original assembly. `asm/` and `data/` are generated from your ROM by `configure.py` and
   ignored by git (only `asm/macros.inc` is tracked); the server rejects pushes that contain any of it.
2. **The ROM stays identical.** After every change `tools/bin/ninja` has to print `mlss.gba: OK (fa2314c2…)`.
   If you changed anything in `config/`, `tools/bin/ninja expected` has to be OK as well.
3. **No tricks to force a match.** No inline assembly, no `register` variables, no `asm("")`, no macro or helper
   function that is only there for the compiler. `volatile` is for registers, DMA sources and what an interrupt
   changes (the four locals in two functions of `src/field/enemies/blooper_sand_cheep.cpp` are the one exception that was in
   the original). If something matches only in an odd form, a type or a call nearby is wrong:
   [docs/matching.md](docs/matching.md) says what to look for.

## Changing a function

```sh
tools/setup.sh && python3 configure.py    # once, see README.md
$EDITOR src/battle/damage.cpp
python3 tools/asmdiff.py bro_attack_hit   # one function: MATCH, or a diff of the instructions
tools/bin/ninja                           # everything: mlss.gba: OK
```

In the diff `-` is the original and `+` your version; offsets are relative to the start of the function, calls
show the called symbol. `asm/UNIT/FUNC.s` has the original of every function. If your version does the same
but comes out differently, [docs/matching.md](docs/matching.md) lists the compiler's habits.

Every function needs a prototype, and it belongs into the header of the file that defines the function. One that no
other file uses is `static`.

## Style

`.clang-format` has the layout; run `clang-format -i` on the files you changed. What it does not decide:

- **Paragraphs**: a blank line separates the steps of a function: after the declarations, around an `if`, a loop or
  a `switch` that takes several lines, between the cases of a `switch` (unless every case is a line or two), after an
  early `return` or `break`, and where a run of assignments or calls turns to something else. A value stays with the
  lines that use it at once. Paragraphs of 3 to 8 lines read best.
- **Declarations** stand where a variable gets its value, not in a wall at the top of the function. Only what a loop or several
  branches share is declared before them, and what belongs together (`s32 x, y, z;`) on one line.
- **Steps**: in a function of more than about 30 lines a short comment above each step says what happens there. It names the thing
  in the game (`/* the ring turned: back to the command list */`), not the C.
- **Braces**: all branches of an `if` or none. None only if every condition and every branch is a single line. A
  `case` has braces only if it declares something.
- **Groups**: in lists of macros, members, methods and prototypes a blank line separates what does not belong together; in
  a big class a comment says what each group of methods is for. A comment that is too long to stand behind a line goes
  above it.
- **Sections**: a long file has headings (`/* ====`) where its subject changes. The code follows the order of the ROM,
  so a subject can come up twice; the short steps often stand together at its end.

And:

- **One struct for one kind of object**, in `include/struct/` (or in the header of the module that owns it).
  No casts between two views of the same memory: what differs from user to user is a named union
  (`obj->u.bro`, `actor->work`). Flags are bit fields in their struct.
- **Names**: functions `module_verb_object` in snake_case, states of a state machine by what happens in them
  (`splash_bros_low_drop`), types `CamelCase` (in the C++ files without `struct` or `enum` in front: `Actor *obj`),
  fields `camelCase`, globals `gCamelCase`, macros and enum constants `UPPER_CASE`. A field whose meaning nobody knows
  is `unkXX` with its offset; that is better than a wrong name.
- **Language**: American English in names, comments and documents (`color`, `behavior`, `center`, `gray`, `canceled`).
- **Constants** for ids, states, flags and sizes: an enum or `#define` in the header of the thing they belong
  to, once. Some that are needed everywhere:
  - `HEAP_IWRAM` and `HEAP_EWRAM` say which heap `new` takes, `KEY_SLOT_PAD` and `KEY_SLOT_GAME` which keys are read
    (the buttons as they are, or what the game makes of them).
  - Sound effects are `SE_*` and stand only in `include/struct/sound_ids.h`, songs are `SONG_*` in `include/struct/songs.h`.
    Their numbers overlap: `play_sound` takes the first, `music_play` the second.
  - Saved flags and variables are `FLAG_*` and `VAR_*` in `include/struct/game_vars.h`. The first of a row that a number is
    added to ends in `_BASE` (`FLAG_BLOCK_HIT_BASE + blockId`).
- **Truth values** are `bool` with `true` and `false`.
- **Fixed-point numbers**: positions are 24.8 (0x100 is one pixel). `pos / ONE_PIXEL` are the whole pixels, `16 * ONE_PIXEL`
  is a distance on the map. Scales, factors and speeds in pixels per frame have 8 bits of fraction, too, and are written
  `Q8(1.5)` (`include/global.h`). `Q8` cuts off as the original did: `Q8(0.99)` is 0xFD. Angles, masks, registers and numbers
  nobody is sure about stay as they are.
- **Control flow** with `if`, `switch`, loops and early `return`. No `goto`, apart from the handful that are
  left: [docs/matching.md](docs/matching.md) says why for each of them, except for those in `src/sound/sound_driver.c`.
- **Repetition**: steps with a body of their own that stand several times in a file go into a plain `static` function, if
  every place still matches with it. The compiler copies small functions into their callers by itself, so `inline` is not
  needed. If they do not match, the original had them written out or in a macro. We have a macro only for what
  the ROM repeats dozens of times: [docs/matching.md](docs/matching.md) lists them with the proof for each.
- **Comments** say what one cannot see in the code: units, the reason for an order, what a value means. Above
  a function one or two sentences are enough; the file starts with what it is about.
- **Access**: fields are read and written directly, without getters. `private:` stands only where a class has methods that
  nobody else calls and needs no `friend` for it (`TileRing`, `ShopMenu`, `PauseMenu`).
- **Bugs of the original** stay, with a comment that says so and a line in [docs/curiosities.md](docs/curiosities.md).

## Names and symbols

- `config/symbols.txt` gives every function, table and RAM variable its name and address.
  `python3 tools/rename.py OLD NEW` renames one everywhere (`config/`, `asm/`, `src/`, `include/`).
- The files in `data/` use the names of enums and `#define`s too. `tools/constants.py` reads them from the headers, and
  `MEANINGS` in `tools/scripts.py` (arguments of script commands) and in `tools/initializers.py` (fields of structures)
  says which belong where. `rename.py` does not touch these lists. If you rename an enum or a constant that stands in
  them, or move it to another header, change `MEANINGS`, or `SOURCES` and `DEFINES` in `tools/constants.py`, by hand and
  run `python3 configure.py`.
- `asm/` is written from `config/symbols.txt`, so edits in it are overwritten. When C and assembly name the same
  address differently (`gSceneFlags` and `gScene+0x200`), give the struct its size
  (`03002200 gScene ram size=…`) and remove the symbol in between, then run `python3 configure.py`.
- Routines that are copied to RAM lie in blocks and are called as `base + (routine - block)`. The first routine
  and its block have one address and two names: `dup=NAME` in `config/symbols.txt` gives the second one. The end
  of a block is the start of the next routine and gets its name with `end=NAME`. A symbol of kind `label` is a
  place inside a function that other code refers to.
- `config/pool_numbers.txt` lists literals that look like addresses and are numbers. A variable whose address the source
  gives as a number (`gObjLists`) has the flag `fixed` in `config/symbols.txt`.
- *Mario Bros.* (`src/mario_bros`) is a program of its own with its own `config/mario_bros/symbols.txt`: its names are
  independent of those of the main game, and it shares only a few headers with it (`global.h`, `gba/`, `agb/`, the link port). A
  symbol of kind `number` there is no address but a number that the linker gives (Nintendo's sound driver asks for
  the address of the symbol).
- The battle for consoles without a cartridge (`config/mario_bros_battle/`) is built from the same files with `BATTLE_PROGRAM` defined.
  So a change in `src/mario_bros` has to match in both programs. What is different stands behind `#ifdef BATTLE_PROGRAM`, or
  in a file of the same name in `src/mario_bros_battle`. The program that receives it (`src/mario_bros_boot`) has code of its own.
- **Pictures** have the name of what they show, as the source calls it. The tiles of the sprite `FX_SPRITE_…` or `SPRITE_…` are
  `g…Tiles`, its animations `g…Anims`, its colors `g…Palette`. If a place has several, the number of the map, song or enemy follows.
  What nothing uses begins with `gUnused`.

## Variables and tables

Every variable and every table is defined in one file, the one that owns it, and declared `extern` in the header of that file.
The file defines them in the order of their addresses: the compiler keeps it, and the ROM check notices when it changes.
What no other file uses is not declared anywhere else.

The values of a table are the game's and not in the repository. The source includes them from `data/`, where `configure.py` writes
them from the ROM:

```cpp
#include "data/battle/battle_data/gBattles_refs.inc"

BattleEntry gBattles[] = {
#include "data/battle/battle_data/gBattles.inc"
};
```

- The rows look the way the type of the table says: numbers, strings, names of enum constants and flags, of functions and of other tables. So a
  wrong field in the structure shows at once. After you changed a structure or added a table, run `python3 configure.py`.
- `NAME_refs.inc` is there if the table points to something: it declares that, or defines it if it lies in front of the table and
  nothing else names it. Such a small table gets its name from the big one (`gMapTileAnims_8_2_frames`). Leave the line out at first:
  the tool says when it is missing.
- A few values that say how the code works, such as the start of an effect or the order of some menu entries, stand in the source itself.
- Where a table begins and ends, `config/symbols.txt` says (`size=`), and `config/units.txt` has the range of a file's tables and
  strings (`.rodata`), of its tables that are not `const` (`.data`) and of its variables (`.bss`). A file without functions is fine
  (`src/field/map_tables.cpp`).
- C variables without a value are placed by the linker in the order of a hash of their names, which nobody knows here. So `tools/commons.py`
  takes the order from `config/symbols.txt`.

Data that is no table of a source file is in files of its own, `data/…` in `config/units.txt`. What lies in them is
said by `as=` in `config/symbols.txt`:

| `as=` | What it is |
|---|---|
| `tiles` | Tiles as a picture, an indexed `….png` |
| `palette` | A palette, `….pal` (JASC-PAL) |
| `sprite` | The cells and animations of a sprite, `….sprite.json` |
| `map`, `metatiles`, `tilemap` | A binary file of its own for each |
| `tiles.packed`, `palette.packed`, `tilemap.packed` | The same, but compressed in the ROM. The file in `data/` is not |
| `sample` | A sound file, `….wav` (8-bit, mono) |
| `song` | A song of the main game as a score, `….song.txt`, one command per line |
| `text`, `messages` | Strings of the text printer, one per line; messages begin with the size of their box |
| `script.field`, `script.battle`, `script.menu` | Scripts, one command per line, with names for what they jump to and use |
| `offsets` | A table of the distances to other data |
| `song.m4a` | A song of *Mario Bros.*: its tracks in the assembly of Nintendo's SDK, and the header behind them |
| `room.objs`, `room.zones`, `room.blocks` | What is in a room |
| `sensors` | The parameters of the enemies and what they watch, with the names of the fields |
| `u16`, `x8[7]`, `en:ptr,fr:ptr` | Rows of plain values (`x` in hexadecimal), or of a structure that no source declares |

The scripts of the field, those of the battles and the messages of the field are in many files, one for each place or enemy.
`data/scripts/field_scripts.field.script`, `data/scripts/battle_scripts.battle.script` and `data/text/field_message_texts.txt`
list them in ROM order.

[docs/data_formats.md](docs/data_formats.md) shows how to look at each of these and edit it. To change the data, edit the
files in `data/`: `tools/bin/ninja` builds them like sources, and the ROM check then of course fails. `configure.py` stops
instead of overwriting what you changed there.

An address never stands in the code or data as a number. To see whether something still does, put a gap somewhere: all that follows
moves, and the game has to play on as before.

## Files

`config/units.txt` lists the source files in ROM order with their address ranges. The names of the original files
are unknown, but not their borders: a run of short functions in the reverse order of the source is the end of a
file. The order of the definitions matters: big functions come out in the order of the source, small ones follow
at the end in the reverse order, and a small function is copied into the functions below it and called by those above
it (see [docs/matching.md](docs/matching.md)).

Some code was assembly in the original: the start code with the interrupt handler, the ARM routines that are copied
to RAM (drawing, palettes, text, arithmetic), the BIOS calls, the libgcc helpers written in assembly, parts of the
sound driver and the Thumb-to-ARM veneers. Those files are `src/UNIT.s`. Everything a compiler produced is C++ or C.
Inline assembly exists only in two macros that come from Nintendo's SDK, `SystemCall(n)` and `DMA_WAIT_NOPS()`
in `include/gba/gba.h`.

`src/libc`, `src/libgcc`, `src/agb`, and in `src/mario_bros` the sound driver (`m4a.c`) and `multiboot.c`, are library
code; they keep the style they came with, `goto`s included. `m4a.c` was compiled with an older version of the compiler:
the first line of a file (`/* agbcc: … */`) gives the options that are special to it.

## Tools

| Tool | Purpose |
|---|---|
| `tools/setup.sh` | Installs agbcc, agbcp, binutils, ninja, objdiff-cli and capstone (for the disassembler) into `tools/` |
| `configure.py` | Generates `asm/` and `data/` from `baserom.gba` and writes `build.ninja`, linker scripts, `objdiff.json` (runs again by itself when `config/` changes) |
| `tools/asmdiff.py FUNC` | Your source against the original, instruction by instruction. Methods as `Class::method` |
| `tools/check_unit.py UNIT` | One file, also one of `data/`: is the ROM still identical with it? |
| `tools/rename.py OLD NEW` | Renames a function, table or variable everywhere (a method: by hand, in the source and in `config/symbols.txt`) |
| `tools/check_rom.py ROM` | SHA-1 check; on a mismatch names the first misplaced function and the first differing byte |
| `tools/lz77.py` | Packs code that the original has LZ77-compressed (`PACKED_CODE` in `configure.py`: the mixer's inner loops, `src/sound/mixer_iwram.s`) |
| `tools/disasm.py` | The disassembler behind `asm/`; `tools/disasm.py FUNC` prints one function |
| `tools/extract.py` | Writes `data/` and `data/README.md`, with `datatypes.py` (the types of the tables, from the compiler), `initializers.py` (their rows), `scripts.py`, `texts.py`, `samples.py`, `songs.py`, `m4a_songs.py`, `gfx.py`, `tile_colors.py`, `palettes.py`, `sprites.py`, `pack.py`, `parts.py` and `sensor_records.py` |
| `tools/preview_sprite.py --sprite NAME --sheet OUT.png --gif OUT.gif` | Draws a sprite of `data/` with all its animations; `--all --out FOLDER` all of them |
| `tools/render_map.py ROOM OUT.png` | Draws the map of a room, with `--collision --objects --zones --blocks` also what is in it; `--all FOLDER` all of them, `--list` their numbers |
| `tools/tiled_map.py export ROOM FOLDER`, `import ROOM.tmx FOLDER` | A room as a map for Tiled, and back into files for `data/`; `check` does both with all rooms. `maps.py` reads the rooms for these two |
| `tools/songs.py to-midi SONG OUT`, `to-wav SONG OUT` | Exports a song of the main game, `data/sound/songs/….song.txt`, as MIDI or sound; `--all FOLDER` all of them |
| `tools/preview_all.py FOLDER` | All songs, sprites and maps as WAV, MIDI, PNG and GIF; `--only songs,sprites,maps` some of them |
| `tools/constants.py` | Knows the enums and `#define`s of the headers, so that the files in `data/` have names instead of numbers |
| `tools/progress.py`, `tools/progress_svg.py` | Summary of `build/report.json`, and the pictures of the README |
