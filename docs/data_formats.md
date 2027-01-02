# Data formats

What `tools/extract.py` writes to `data/` from your ROM, and how to look at it, hear it and change it. Everything in `data/`
belongs to the game: it is generated on your computer and never committed. `data/README.md` is a short version of this page.

- [Everything at once](#everything-at-once)
- [From the ROM and back](#from-the-rom-and-back)
- [What is where](#what-is-where)
- [File types](#file-types)
- [Sound](#sound)
- [Pictures and palettes](#pictures-and-palettes)
- [Sprites](#sprites)
- [Scripts and texts](#scripts-and-texts)
- [Maps](#maps)
- [Tables](#tables)
- [What is still binary](#what-is-still-binary)
- [Curiosities](#curiosities)

All commands run from the root of the repository. The tools need nothing but Python 3, and every one of them explains itself
at the top of its file; those with options also have `--help`.

## Everything at once

```sh
python3 tools/preview_all.py previews/
```

writes every song, sprite and map as files that any program opens, 5,058 in all with about 270 MB. Half a minute is enough with 16
threads. Your changes in `data/` are in them.

| Folder | Contents | Left out with |
|---|---|---|
| `songs/music/`, `songs/sfx/` | 50 pieces of music and 354 sound effects, each as `NAME.wav` and `NAME.mid` | `--no-wav`, `--no-midi` |
| `sprites/BANK/` | 1,596 sprites, as `NUMBER_NAME.png` with all frames and `NUMBER_NAME.gif` in motion. The 11 banks of `gSpriteTables` have names: `00_field_bros/`, `03_battle_enemies/` … | `--no-sheets`, `--no-gif` |
| `maps/` | The 529 rooms, `room_040_beanbean_castle_town.png`; those without a name are `unnamed` | |
| `maps_overlays/` | The same with the collision, objects, zones and blocks | `--no-overlays` |
| `README.txt` | What is there, with the meaning of the colors, and what was left out | |

- `--only songs,sprites,maps` takes one or two of the three.
- `--sprite-scale N` (2) and `--map-scale N` (1) make each pixel N times as large.
- `--jobs N` is the number of processes, otherwise `PC_CPUS` or one for each core.

Nine entries have nothing to show and are listed as skipped: `gMusic00None` and `gSfx000None`, which have no tracks, and
[seven sprites](#sprites). If a file in `data/` has a mistake, the tool names it, goes on with the rest and ends with an error.

The sections below have the tools for a single song, sprite or room. `previews/` belongs to the game like `data/`: git ignores it.

## From the ROM and back

```sh
python3 configure.py                                # writes data/, if config/ or a tool changed
$EDITOR data/text/menu_texts.txt                    # change something
tools/bin/ninja                                     # builds only what depends on it: a few seconds
python3 tools/check_unit.py data/text/menu_texts    # only this file: is the ROM still identical?
```

`tools/check_unit.py` takes the name of a unit in `config/units.txt`, which is the path without its ending. Pictures, sounds,
sprites and maps belong to the unit of their folder (`data/graphics/menu_obj_tiles`), a part of a script or text to its list
(`data/scripts/field_scripts`). It needs `tools/bin/ninja expected` once.

- **Without a change** everything comes back byte for byte: `mlss.gba: OK (fa2314c2…)`.
- **With a change** ninja ends with `mlss.gba: MISMATCH` and `FAILED: build/mlss.ok`. That is only the comparison with the
  original. `mlss.gba` is there, with your change in it.
- **Files can grow.** All addresses are names, so what follows just moves. There are about 2.4 MB free in front of
  *Mario Bros.*, which stays at 08F50000.
- **Your changes are safe** from `configure.py`: if it has to write `data/` again, it stops and names the files you changed.
- **To get the original back**, delete `data/.stamp` and run `python3 configure.py`. That undoes *all* changes in `data/` and
  removes files that you added, so keep copies of what you need.

What the ROM has in a form of its own, such as sounds and pictures, is turned back into `build/assets/`, and the assembly file
of the unit includes it from there.

## What is where

| Folder | Contents |
|---|---|
| `data/scripts/` | The scripts: `field/` (86 files) and `battle/` (111), two lists of these, the scripts of common objects and of the menus, and `sensor_boxes.s`, the parameters of the enemies on the map |
| `data/text/` | `field_messages/{en,fr,de,it,es}/` (64 files each), their list, eight other files of texts, `fonts.s` and the tables of pointers to the messages |
| `data/sound/` | `songs/` (406), `samples/` (211) and the tables of the driver in `sound_driver/` |
| `data/sprites/` | The cells and animations: `field_sprites/` (825), `battle_sprites/` (501), `menu_sprites/` (46); and in `*_sprite_tables.s` which tiles, animations and colors make a sprite |
| `data/graphics/` | The tiles of the sprites: `field_obj_tiles/` (816 pictures), `battle_obj_tiles/` (268), `menu_obj_tiles/` (85, with the screens of the menus), and `battle_pictures/` (80, with their palettes) |
| `data/gfx/` | `palette_anims.s`, the palettes that change over time, and tables |
| `data/maps/layouts/` | The layers of the rooms (1,488) |
| `data/maps/tilesets/` | The tiles of the rooms (162 pictures) and the metatiles made of them (85) |
| `data/maps/palettes/` | The colors of the rooms (204) |
| `data/maps/anim_tiles/` | The tiles of animations on the map (733 pictures) |
| `data/maps/change_metatiles/` | The metatiles that only the changes of a map use (19) |
| `data/maps/battle_maps/` | The colors (66) and metatiles (31) of the backgrounds of the battles |
| `data/maps/collision.s` | The collision grids |
| `data/maps/tile_anims.s` | What the numbers in these grids mean, the changes of the maps, and the steps of their animations |
| `data/field/` | What is in a room: `room_objs.s`, `room_zones.s`, `room_blocks.s`; and tables |
| `data/minigame/cart_pictures/` | Sprites (14), screens, tiles and colors of the minigames |
| `data/mario_bros/`, `data/mario_bros_battle/`, `data/mario_bros_boot/` | The same for the second program and its two small ones: songs (`songs.s`), samples (23 and 4), tiles, screens, colors and tables |
| `data/agb/`, `data/battle/`, `data/effect/`, `data/math/`, `data/menu/`, `data/script/`, `data/system/` | Tables, nearly all of them defined by the source files of the same name |
| `data/` itself | `rom_header.s`, the names for the linker (`.ld`) and `README.md` |

## File types

There are 7,834 files, `data/README.md` not counted.

| Ending | Files | Contents | In the code | Tool |
|---|---|---|---|---|
| `.wav` | 238 | A sample: unsigned 8-bit PCM, mono | `src/sound/mixer.s`; `WaveData` in `include/mario_bros/m4a.h` | `tools/samples.py` |
| `.song.txt` | 406 | A song of the main game as a score | `SndTrack` in `src/sound/sound_driver.c` | `tools/songs.py` |
| `.png` | 2,153 | Tiles, an indexed picture | `TileArchive` in `include/struct/anim_set.h` | `tools/gfx.py`, `tools/tile_colors.py` |
| `.pal` | 351 | A palette, JASC-PAL | `u16` for each color | `tools/palettes.py` |
| `.sprite.json` | 1,386 | The cells and animations of a sprite | `AnimSetPart` in `include/struct/anim_set.h`, `PartFormat0` to `PartFormat4` in `src/gfx/sprite.cpp` | `tools/sprites.py` |
| `.field.script` | 88 | Scripts of the field | `include/script/script_commands.h` | `tools/scripts.py` |
| `.battle.script` | 112 | Scripts of the battles | the same | `tools/scripts.py` |
| `.menu.script` | 1 | Scripts of the menus | the same | `tools/scripts.py` |
| `.txt` | 329 | Texts and messages | `include/struct/text_obj.h`, `include/struct/text_printer.h` | `tools/texts.py` |
| `.inc` | 1,026 | 1,024 with the rows of a table or what these point to, and the two `songs.inc` of *Mario Bros.* | the type of the table in `src/UNIT.cpp` | `tools/initializers.py`, `tools/m4a_songs.py` |
| `.map` | 1,488 | A layer of a room, binary | `MapLayoutSet` in `include/field/map_data.h` | `tools/maps.py`, `tools/tiled_map.py` |
| `.metatiles` | 135 | 512 blocks of 2×2 tiles, binary | `MetatilePair` in `include/field/map_data.h` | `tools/maps.py` (reads them) |
| `.tilemap` | 68 | A screen made of tiles, binary | `u16` for each tile, as the hardware has it | `tools/pack.py` |
| `.s` | 49 | Assembly: the lists and tables that no source defines, and for each folder of files the order they have in the ROM | `ObjDef`, `RoomZone`, `BlockDef`, `MapTile`, `SpriteEntry` … | `tools/extract.py` |
| `.ld` | 4 | Addresses of the names that only the tools gave, for the build of the original assembly. Not to be edited | | `tools/extract.py` |
| `README.md` | 1 | The short version of this page | | `tools/extract.py` |

What an entry in `config/symbols.txt` has to say so that it becomes one of these is in
[CONTRIBUTING.md](../CONTRIBUTING.md#variables-and-tables).

## Sound

### Samples

A `.wav` plays in any program. To change one, save it as **unsigned 8-bit PCM, mono**; the tool refuses anything else. The rate
is the one at which the sample sounds like the key C4, so another rate means another pitch. Most have 15768 Hz, the rate of the
mixer.

36 of the 238 loop. The loop is in a `smpl` chunk and has to go to the end of the sample; if your editor drops this chunk, the
sample plays only once. An own chunk, `mlss`, keeps the exact pitch and the bytes behind the sample; nothing is lost
without it that one could hear. The samples of *Mario Bros.* have signed numbers in the ROM and unsigned ones in the file like the
others: the build turns them around.

A name says which program (`Prog003`) or which key of a drum kit (`DrumKey36`) plays the sample, and then what it is, if its sound
and its use prove that (`Bass`, `Kick`), or else the song or the sound effect it is heard in. `gToneBank` is the game's own bank and
does not follow General MIDI: programs 0 and 7 are drum kits, the bass is in 3, 26 and 39, and the voices fill most programs from
106 on. In *Mario Bros.*, `Voice` and a number stand for the row of `gToneList`. `Unused` samples are played by nothing.

### Songs

```sh
python3 tools/songs.py to-wav data/sound/songs/gMusic10Battle.song.txt battle.wav      # 16-bit, stereo, 15768 Hz
python3 tools/songs.py to-midi data/sound/songs/gMusic10Battle.song.txt battle.mid
python3 tools/songs.py to-midi --all midi/                                             # all 406
```

`to-wav` mixes with the samples in `data/sound/samples/`, so you hear your changes, or with those in `--samples FOLDER`. Both
commands play until every track has jumped back once, and at most `--max-secs` (120) seconds. The way from MIDI back to a score
does not exist: edit the text. [scripts_and_engine.md](scripts_and_engine.md#songs-and-samples-as-files) shows one, and the top
of `tools/songs.py` lists all commands.

### The songs of Mario Bros.

These are for Nintendo's driver (`m4a`) and have no export. `data/mario_bros/songs.s` has 87 songs, `data/mario_bros_battle/songs.s`
71, one command per line with the names of Nintendo's SDK. Each of the two includes the `songs.inc` next to it, which defines
all the names:

```text
	.byte VOICE, 17
	.byte N24, Cn3, v100      @ a note: 24 ticks long, key C3, velocity 100
	.byte W24                 @ the time until the next command
	.byte N24, En3
	.byte FINE
```

A quarter note has 24 ticks here and 48 in the main game. A line that begins with an argument instead of a command repeats the
last command.

## Pictures and palettes

**`.png`** files are indexed, 16 tiles of 8×8 pixels in a row. Only the numbers of the colors count, not the colors:

- Keep the file indexed and its colors in their order. Programs that sort or drop colors destroy it.
- Tiles that the game draws with several palettes have these one after the other, 16 colors each. Of each pixel the low 4 bits
  count, so it does not matter in which of the palettes you paint.
- Color 255 marks the places behind the last tile.
- For 17 pictures the tools do not know a palette, and they are in grays: seven in `battle_pictures/`, two in
  `menu_obj_tiles/`, seven in `anim_tiles/` and `gFieldAnimTiles.png` of *Mario Bros.*

> **The pictures in `data/graphics/*_obj_tiles/` look cut up and jumbled. That is how the ROM has them, not a mistake of the tool.**
> The hardware draws a character from several rectangles of 8×8 to 64×64 pixels (OAM parts), so the developers' sprite compiler cut each
> finished frame into such pieces. A piece that several frames share is stored only once: the 100,104 parts of all cells use 21,171
> pieces. The tiles of each piece follow one another in the order in which the hardware counts them (1D mapping), so one of 32×32
> pixels is 16 tiles in a line. `tools/gfx.py` shows this long line of tiles, 16 to a row. Which piece belongs where is in the cells of the
> `.sprite.json`.
>
> To see whole characters, use `tools/preview_sprite.py` for one sprite ([Sprites](#sprites)) or `tools/preview_all.py` for all
> ([Everything at once](#everything-at-once)).

All tiles are pictures. There is no `.4bpp` or `.4bpp.packed` left in `data/`; these are only in `build/assets/`.

**`.pal`** files open in most paint programs, or edit the lines `red green blue` by hand. The ROM has 5 bits for each, so the low 3
bits of your numbers are cut off. Where the name ends in `Bright`, it is the palette for the Game Boy Player.

Both are compressed again where the original was: `tools/pack.py` packs exactly like the tools of the developers.

To see what a file becomes without building the ROM, call the tool as the build does. The ending of the output says what it is:

```sh
python3 tools/gfx.py encode data/graphics/field_obj_tiles/gFieldGoombaTiles.png goomba.4bpp.packed
python3 tools/palettes.py encode data/maps/palettes/gMapPalette000.pal map.palette
```

## Sprites

A sprite is made of three things: cells and animations (`.sprite.json`), tiles (`.png`) and colors. In the JSON you can add
parts, cells and frames: offsets, counts and the tile map are worked out by the build. The top of `tools/sprites.py` explains
each field, [scripts_and_engine.md](scripts_and_engine.md#sprites) the formats of the parts.

```sh
python3 tools/preview_sprite.py --sprite gMarioAnims --sheet mario.png --gif mario.gif --scale 4
python3 tools/preview_sprite.py --bank 3 --index 94 --gif beanie.gif --anim 0       # by its place in gSpriteTables
python3 tools/preview_sprite.py --bank 8 --out sprites/                             # a whole bank; --all for all 11
```

The sheet has all frames, the GIF plays the animations one after the other. `--bright` takes the colors for the Game Boy Player.

**Colors.** With a name or a number, cells and tiles come from `data/` with your changes, but the palettes from `baserom.gba`. To
see other colors, give all three files yourself. This also works without a ROM:

```sh
python3 tools/preview_sprite.py --sprite data/sprites/battle_sprites/gBattleWigglerAnims.sprite.json \
    --tiles data/graphics/battle_obj_tiles/gBattleWigglerTiles.png \
    --palette data/graphics/battle_pictures/gWigglerAngryPalette.pal --gif wiggler.gif
```

The palettes of the sprites are not `.pal` files but rows of numbers, `gSpritePalettes_…` in `data/sprites/*_sprite_tables.s`. To
change one, write your colors as a `.pal` and turn them into such numbers:

```sh
python3 tools/palettes.py encode mine.pal mine.palette && od -An -v -tu2 -w24 mine.palette
```

**Seven of the 1,603 sprites show nothing.** Six have 256 colors and no parts, as the code draws them itself: `gBattleTanoombaTailAnims`,
`gBattleRingHalfAnims` and `gBattleShadowAnims10` to `13`. The seventh, `gEmptyObjAnims`, has only transparent tiles.

## Scripts and texts

The longest files are split: by place for the field, by enemy or battle for the battles, and by language and place for the
messages. The ROM has them in one piece, so a list keeps their order:

| List | Its files |
|---|---|
| `data/scripts/field_scripts.field.script` | 86 in `data/scripts/field/` |
| `data/scripts/battle_scripts.battle.script` | 111 in `data/scripts/battle/` |
| `data/text/field_message_texts.txt` | 320 in `data/text/field_messages/{en,fr,de,it,es}/` |

- A line `include field/stardust_fields.field.script` takes in a file, with the path from the folder of the list. Above it a comment
  says what is in there.
- A place whose scripts lie apart in the ROM has several files: `stardust_fields`, `stardust_fields_2` …
- For a script of your own, make a file and add an `include` to the list.
- To find the script of an object, look for its label: `grep -rn '^gStardustFieldsScript:' data/scripts`.
- The messages of a place have the same file name in all five languages. `data/text/field_messages.s` has the rows of
  `gFieldMessages` that lead to them.

How scripts and texts are written is in [scripts_and_engine.md](scripts_and_engine.md#from-the-rom-to-readable-files), with all
codes in braces [further down](scripts_and_engine.md#texts). A mistake stops the build with the file and the line.

`data/scripts/sensor_boxes.s` has the 377 records of `gSensorBoxes`, 38 with the parameters of enemies and 339 with what they watch.
Each says which behaviors use it and has the names of the fields; [field.md](field.md#parameters-and-sensor) explains them.

## Maps

### Draw a room

```sh
python3 tools/render_map.py --list                                      # the 529 rooms and the places they belong to
python3 tools/render_map.py 40 town.png
python3 tools/render_map.py 40 town.png --objects --zones --blocks --collision --scale 2
python3 tools/render_map.py 40 sky.png --layer 0                        # only BG1; 1 is BG2, 2 the main layer
python3 tools/render_map.py --all maps/                                 # room_000.png to room_528.png
```

The pictures show a room as it is at first, without what scripts and animations change.

### Edit a room in Tiled

```sh
python3 tools/tiled_map.py export 40 town/                              # room_040.tmx and its two tilesets
python3 tools/tiled_map.py import town/room_040.tmx --check             # what is different from data/?
python3 tools/tiled_map.py import town/room_040.tmx changed/            # writes the parts to changed/
```

`import` **never writes to `data/`**. It puts one file for each part into the folder and prints where it belongs:

| Part | Where it goes |
|---|---|
| `gRoom040Layer0.map` … | copy it over the file in `data/maps/layouts/` |
| `gRoom040Collision.s` | in place of these rows in `data/maps/collision.s` |
| `gRoomObjLists_40_objs.s` | in place of this list in `data/field/room_objs.s` |
| `gRoomZoneTables_40_zones.s` | the same in `data/field/room_zones.s` |
| `gRoomBlockTables_40_blocks.s` | the same in `data/field/room_blocks.s` |

What to watch out for:

- **New or fewer rows** in a list: its header has the number, and you have to change it yourself. `import` reminds you. The header
  stands behind the lists. For zones and blocks the number is the first `.byte`. For objects it is in the upper 5 bits of the first
  `.2byte`, so one object more is `0x800` more; below it are the numbers of the palettes (5 bits) and the sprites (6 bits).
- **Shared parts.** 45 layers and 13 grids belong to more than one room, and the rooms 511 to 528 share one set of objects, zones and
  blocks. They all change together.
- **Different sizes.** In 15 rooms the layers are not of the same size. In the rooms 30, 450 and 451 the grid is larger than the main
  layer. Tiles outside of a layer's own `columns` and `rows` are refused.
- **Only what fits.** A layer consists of whole screens of 15×10 cells with metatiles 0 to 1023, which cannot be turned or mirrored. Save
  the layers as CSV.
- **Metatiles** themselves cannot be edited this way, only placed.

`python3 tools/tiled_map.py check` exports and imports all rooms, or those you name, and compares them with `data/`.

### The other files

- **`data/maps/collision.s`**: 501 grids that rooms use and 8 that none does. Each row of cells is a line, and above the grid
  stands which table the numbers belong to and which rooms have it.
- **`data/maps/tile_anims.s`**: these tables, `gMapGridTiles_0` to `gMapGridTiles_13`, a line `map_tile floor=2, prio=1 …` for
  each number, with the fields of `MapTile` that are not 0 ([field.md](field.md#cells)). Also the lists of animations and of changes, a
  change being a rectangle: x, y, columns, rows, and then its cells.
- **`data/maps/anim_tiles/`** has the pictures of these animations, **`data/maps/change_metatiles/`** the metatiles that only
  changes bring into a map.

## Tables

`data/UNIT/TABLE.inc` has the rows of a table that `src/UNIT.cpp` or `src/UNIT.c` defines, `TABLE_refs.inc` what these rows point to. The
first line names the fields. Everything that has a name in the C has it here too. You can add rows if the code does not
count on their number. See [CONTRIBUTING.md](../CONTRIBUTING.md#variables-and-tables).

## What is still binary

Three kinds of files, 1,691 in all, are still as they are in memory. They are grids of small numbers, which text would not make
clearer:

| Ending | Format | How to look at it and edit it |
|---|---|---|
| `.map` | Two bytes: screens across and down. Then the rows, 10 bits for each metatile, packed by fours (the top of `tools/maps.py`) | `tools/render_map.py` and `tools/tiled_map.py` |
| `.metatiles` | 4,096 bytes: 512 metatiles of four entries, upper left, upper right, lower left, lower right | `tools/render_map.py` draws them, and the tileset `room_NNN_metatiles.png` of `tools/tiled_map.py export` shows the 1,024 of a room. There is no editor for them |
| `.tilemap` | Entries row by row. How many are in a row is only in the code that draws it | There is no tool for them. A tilemap editor that opens raw GBA maps can |

An entry has 16 bits, as in the hardware: the tile (bits 0–9), mirrored left to right (10) and upside down (11), and the
palette (12–15).

`.tilemap` files are not compressed in `data/`, although 55 of the 68 are in the ROM. The build does that.

The palettes of the sprites are not binary but not colors one can see either: see [Sprites](#sprites). They stay in the tables,
because these point to them by number and a sprite can have several.

## Curiosities

What came to light when the formats were taken apart:

- **The save library can be heard.** Program 3 of the wave channel asks for wave 4, but there are only 0 to 3. So the driver plays
  what lies behind them: the version of the EEPROM library, `EEPROM_V124`. 16 sound effects do that, `gSfx135ThunderSpark` and
  `gSfx214HammerFlattens` among them. `to-wav` does it as well.
- **Nobody uses the LFOs.** The driver can let pitch and volume swing, with six commands for it. None of the 406 songs has one.
- **The packer is known to the byte.** All 1,353 compressed files (1,297 with tiles, 55 screens and a palette) come out of
  `tools/pack.py` as they are in the ROM. 1,338 have the game's own format, the others those of the BIOS.
- **No animation is a mirrored one.** The format of the animation sets can say "like number 3, but turned around". None of the 1,386
  sets does.
- **The scripts are long.** They have 81,552 commands. In 56,858 of them at least one argument is a name instead of a number: a
  constant, a variable, another script or a text.

[curiosities.md](curiosities.md) has the bugs of the game and what its developers left unused.
