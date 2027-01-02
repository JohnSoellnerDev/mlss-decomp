# Scripts and engine

The parts that the field, the battles and the menus share: scripts, flags, texts, sprites, effects and sound. At the
end, how *Mario Bros.* reaches other consoles.

- [Scripts](#scripts)
- [Flags and variables](#flags-and-variables)
- [From the ROM to readable files](#from-the-rom-to-readable-files)
- [Texts](#texts)
- [Sprites](#sprites)
- [Effects made of points](#effects-made-of-points)
- [Sound](#sound)
- [*Mario Bros.* and its multiboot programs](#mario-bros-and-its-multiboot-programs)

## Scripts

The story, the people on the map, the choices of the enemies in a battle and the scenes in the menus are scripts:
lists of commands that an interpreter runs. The code is in `src/script/`.

### Three sets of commands

| Set | Class | Scripts | Commands |
|---|---|---|---|
| `SCRIPT_COMMANDS_FIELD` | `FieldScript`, `SideScript` (both are `ScriptTask`s) | rooms and objects | `src/script/field_script.cpp` |
| `SCRIPT_COMMANDS_BATTLE` | `BattleScript` | what enemies do, tutorials, scenes in a battle | `src/script/battle_script.cpp` |
| `SCRIPT_COMMANDS_MENU` | `MenuScript` | scenes in the shops and menus | `src/script/menu_script.cpp` |

All of them inherit from `ScriptCommands`, whose commands mean the same everywhere: waiting, branches, variables,
music, text boxes, goods. These are in `src/script/shared_cmds.cpp`. The numbers and names of all commands are in
`include/script/script_commands.h`.

The handlers of a class all look the same, so that they fit in one table:

```cpp
u32 ScriptCommands::cmd_turn_dpad(ScriptThread *thread, s32 *args);
s8 ScriptTask::cmd_set_behavior(FieldObj *obj, ScriptThread *thread, s32 *args);
```

They return 0 if the thread is to stop for this frame. A command that waits for something sets `thread->pc` back to
`thread->cmdStart` and runs again in the next one.

### Threads

A `ScriptThread` (`include/struct/script.h`) is one script that runs: where it is, sixteen variables of its own, its
loops, what it waits for (`enum ScriptThreadFlags`) and who called it. In a room each object has one
(`FieldObjAi.thread`), and the story has four. In a battle there is one for the battle and one for each enemy, among
others. All threads of a task get a turn in each frame, and each runs until it waits.

### How a command is stored

`script_fetch_command` in `src/script/script_vars.cpp` reads a command. It is a stream of bits:

| Part | Size | |
|---|---|---|
| number | 1 byte | |
| mask | 1 bit for each argument | set: this argument is the number of a variable, not a value |
| extra argument | 13 bits, only for some commands | the variable that gets the result |
| arguments | as many bits as each needs | with a sign for some. An address takes four whole bytes and starts on a new byte. |

The rest of the last byte is skipped. `script_read_bits` (`src/script/script_bits.s`) runs in IWRAM, since almost
every argument goes through it. How many arguments a command has and how wide they are is in five tables for each set:
`gScriptHasExtraArg`, `gScriptArgCounts`, `gScriptArgWidths`, `gScriptArgSigned` and `gScriptFirstArgs` in
`src/script/script_tables.cpp`. `tools/scripts.py` reads the same tables.

## Flags and variables

The scripts keep everything in `gGameVars` (`include/struct/game_vars.h`). Flags and variables share one row of
numbers, and the same functions read both (`get_var`, `test_flag`, `set_flag`):

| Number | Contents | Saved |
|---|---|---|
| `0`–`0x1B5F` | flags | yes |
| `0x1B60`–`0x1B7F` | flags of the room, cleared with each room | no |
| `0x1B80`–`0x1B8F` | flags of the thread | no |
| `0x1B90`–`0x1CB7` | variables of 8 bits (`vars8`) | yes |
| `0x1CB8`–`0x1CD7` | variables of 8 bits for the room (`roomVars8`) | no |
| `0x1CD8`–`0x1D17` | variables of 16 bits (`vars16`) | yes |

A script has faster variables in front of these. In an argument the numbers mean:

| Number in a script | Contents |
|---|---|
| `0`–`15` | the sixteen of the thread |
| `16`–`52` | those of the running script task. Some are set by the game: who leads, what was touched (`FIELD_VAR_*`, `BATTLE_VAR_*`, `MENU_VAR_*`). `VAR_TEXT_NUMBER` is the number a text shows. |
| `53`–`60` | `gGameVars->words`, not saved |
| from `61` on | the flags and variables of the first table, plus 61 |

Flags with a name start with `FLAG_`, variables with `VAR_`. Where many flags lie in a row, the name of the first one
ends in `_BASE`, and a number is added to it:

| Base | Number added |
|---|---|
| `FLAG_SHOP_TIER_BASE` | 1–5, the highest one decides what the shops sell |
| `FLAG_SHOP_NEW_GOODS_BASE` | the shop: it has something new |
| `FLAG_ENEMY_DEFEATED_BASE` | the flag number of an enemy |
| `FLAG_OBJ_BROKEN_BASE` | the flag number of a rock |
| `FLAG_BLOCK_HIT_BASE` | the number of a block or a bean spot |

[field.md](field.md#what-is-gone-for-good) says where the last three come from.

## From the ROM to readable files

`configure.py` writes `data/` from your ROM. Nothing in there is a raw dump if the tools know what it is: numbers that
have a name in the C get it, addresses are labels, scripts and texts are text. [data_formats.md](data_formats.md) has all kinds of
files and shows how to edit them.

| Tool | |
|---|---|
| `tools/extract.py` | walks through `config/`, cuts the data into its tables and files and gives names to what only a pointer leads to |
| `tools/initializers.py` | writes the rows of a table for the C++ source (`data/UNIT/TABLE.inc`) |
| `tools/scripts.py` | turns scripts into commands (`data/scripts/**/*.script`) and back into bytes when the game is built |
| `tools/texts.py` | the same for texts (`data/**/*.txt`) |
| `tools/parts.py` | divides the longest files of both into one for each place, enemy or battle, and reads the lists of these |
| `tools/sensor_records.py` | names the fields in the records of the enemies (`data/scripts/sensor_boxes.s`, [field.md](field.md#parameters-and-sensor)) |
| `tools/samples.py` | turns samples into sound files (`data/**/*.wav`) and back |
| `tools/songs.py` | the same for the songs of the main game (`data/sound/songs/*.song.txt`), and exports them as MIDI or sound |
| `tools/m4a_songs.py` | writes the songs of *Mario Bros.* as assembly with the names of Nintendo's SDK |
| `tools/gfx.py` | turns tiles into pictures (`data/**/*.png`) and back; `tools/tile_colors.py` finds the palettes they are drawn with |
| `tools/palettes.py` | the same for palettes (`data/**/*.pal`) |
| `tools/sprites.py` | the same for the cells and animations of sprites (`data/**/*.sprite.json`); `tools/preview_sprite.py` draws them |
| `tools/pack.py` | unpacks what is compressed in the ROM, and packs it exactly like the original |
| `tools/constants.py` | reads the enums and `#define`s of the C, so that the others can use their names |

Everything can be turned back into exactly the same bytes. The build does it every time, and the check of the ROM
would fail otherwise. Where the original has something in bits that nobody reads, the files keep it; in a script it
stands behind a `!`.

Most scripts and messages are of the field, and of these `data/` has a file for each place and, with the messages, for each
language: `data/scripts/field/stardust_fields.field.script`, `data/text/field_messages/en/stardust_fields.txt`. In
`data/scripts/battle/` there is one for each enemy. In the ROM they follow one another without a border, so a list keeps their
order, `data/scripts/field_scripts.field.script` for example:

```text
# gStardustFieldsScript
include field/stardust_fields.field.script
```

A place whose scripts lie apart has several files, `stardust_fields_2` and so on. In the lists you can add files of your own.

A script looks like this (made up, not from the game):

```text
gExampleScript:
	branch_if CMP_EQ, $FIELD_VAR_LEAD_HERO, PARTY_MARIO, true, gExampleScript_2
	set_var $12, BINOP_NONE, 1, 0
	wait 30

gExampleScript_2:
	return
```

`$12` is a variable, and a name behind `$` one that the game sets. A number above 60 without a name, such as `$447`,
is game variable 447 − 61. A row of a table looks like this, and the source includes it between its braces:

```text
/* codes, routine, hitFlags, openFlags, dodge */
{ gExampleAttacks_0_codes, example_attack_start, 0, ATTACK_OPEN, DODGE_JUMP },
```

The goods are an example of tables that point to each other. In `src/system/party.cpp` each kind has an array of its texts,
one of pointers to them and a table, `gBeanTexts[LANGUAGES][BEANS][2]`, `gBeanNames[BEANS][LANGUAGES]` and `gBeanTable`, and each
pointer names its place in the array (`gBeanTexts[…]`) instead of a distance in bytes. `gBeanTable` has the four beans only. The
rows are named in `include/struct/goods.h`.

Which names an argument or a field can have is listed in `MEANINGS`, in `tools/scripts.py` for commands and in
`tools/initializers.py` for structs, in a small language that the top of `tools/constants.py` explains: `CompareOp` is
an enum, `Key*` a set of flags. A number that no name fits stays a number. If you rename an enum or a constant that is
mentioned there, change it there as well ([CONTRIBUTING.md](../CONTRIBUTING.md#names-and-symbols)).

## Texts

There are two layers.

**`TextPrinter`** (`src/text/text_printer.cpp`) draws letters into tiles, pixel by pixel, with the cursor at any
place. It knows fonts, colors, letters of double width or height and the alignment of a line. Twelve routines do the
drawing, for letters 8, 12 and 16 pixels wide in four sizes each (`src/text/glyph_routines.s`).

**`TextLayer`** (`src/text/text_system.cpp`) is the task behind the text boxes. It has five of them
(`TEXT_BOX_COUNT`), each with a frame (speech, shouting or a plaque), and prints letter by letter, waits for a button,
turns the pages, shows choices and plays the sound of the voice.

The byte `0xFF` in a text starts a command. In `data/` commands stand in braces:

| Written | Meaning | Handled by |
|---|---|---|
| `{page}`, `{end}`, `{fast}`, `{pause}`, `{choice}` | next page, end, the rest of the page at once, wait for the script, a choice | `TextLayer` (`enum TextCode`) |
| `{wait n}`, `{key n}`, `{place n}`, `{mark n}` | wait, wait for a button, top or bottom of the box, the mark of an option | `TextLayer` |
| `{item n}`, `{number n}`, `{digits n}` | put in a name or a number (`gTextInsert`) | `TextLayer` |
| `{color n}`, `{size n}`, `{font n}`, `{align n}`, `{width n}`, `{space n}` | how the letters look | `TextPrinter` (`enum TextCommand`) |
| `{right n}`, `{left n}`, `{down n}`, `{up n}` | move the cursor | `TextPrinter` |

A letter that only another set of the font has is `{1:0A}`, a byte without any meaning `{XX}`. The list at the top of
`tools/texts.py` is complete.

## Sprites

`src/gfx/sprite.cpp` draws everything that is not a background. A `Sprite` is one picture that plays an animation.

### Where the pictures come from

Sprites are numbered by bank and place in `gSpriteTables`. A `SpriteEntry` (`include/struct/anim_set.h`) names three
things: a **palette**, a block of **tiles** and an **animation set**. There are two sets of palettes, as the screen of
the Game Boy Player is brighter (`gSpritePalettes`, `gSpritePalettesBright`).

An animation set is one block of bytes:

- a **header** (`enum AnimSetPart`) with the places of the parts,
- **animations**: how many frames, then a pair of cell and duration for each. 0 frames means: another animation,
  mirrored. No sprite of the game makes use of that.
- **cells**: the picture of a frame, as a list of hardware sprites ("parts") with their place,
- a **tile map** that says which tiles a cell needs, so that only those of the present frame are in VRAM.

The parts come in six formats to save space:

| Format | Bytes per part | |
|---|---|---|
| 0 | 6 | the three attributes of the hardware as they are |
| 1 | 5 | with a matrix, a palette and a second priority |
| 2 | 4 | with a palette, without a matrix of its own |
| 3 | 4 | as 2, with a priority and a higher tile number instead of the palette |
| 4 | 3 | small offsets, mirrored only left to right |
| 5 | 3 | as 4, with more tiles instead of the mirror |

### Sprites, pictures and palettes as files

Each kind has a format that common programs open, and the build turns it back into the bytes of the ROM, in `build/assets/`:

- **Tiles** are an indexed PNG, 16 tiles in a row. Only the numbers of the colors count, so keep it indexed and the colors in
  their order. The PNG shows the palettes of the game, but to change these, edit the palette. Tiles that are drawn with
  several palettes have them one after the other in the PNG (`tools/gfx.py`).
- **Palettes** are JASC-PAL files. The ROM has 5 bits for each of red, green and blue, so the nearest darker of 32 steps counts.
- **Animation sets** are JSON, here with made-up numbers:

```text
"animations": [
  {"frames": [{"cell": 0, "duration": 8}, {"cell": 1, "duration": 8}]}
],
"cells": [
  {"format": 3, "parts": [
    {"x": -8, "y": -32, "size": "16x32", "tile": 0},
    {"x": 8, "y": -16, "size": "8x16", "tile": 8, "flipX": true}
  ]},
```

The top of `tools/sprites.py` explains all fields. Places and counts are not in the file: the build works them out, and the
tile map too. So a cell can get more parts and an animation more frames. To see a sprite without the game:

```sh
python3 tools/preview_sprite.py --sprite gMarioAnims --sheet mario.png --gif mario.gif --scale 4
python3 tools/preview_sprite.py --bank 8 --out sprites/       # all of a bank of gSpriteTables
```

Much of it is compressed in the ROM. The game has its own format for that, made of repeats, runs and pairs
(`tools/pack.py`), and uses those of the BIOS, LZ77 and Huffman, in a few places. In `data/` nothing is compressed.

### From a sprite to the screen

1. Each frame `sprites_draw` goes through the list of sprites (`gActiveObjList`), gives each one tiles in VRAM and a
   matrix if it is scaled or turned, and picks the cell.
2. The drawing routine of its format (`draw_parts_format0` to `draw_parts_format5`) writes its parts into `OamNode`s,
   a linked list. The ones the game needs most run in IWRAM.
3. The nodes are sorted by their key, and so by depth, and written to the shadow OAM.

The sizes of things on the map are not in the sprites but in tables of their own, `gSpriteSizeTables` in
`src/field/obj.cpp`: one row of seven bytes for each sprite, with the box for other objects and the box for the tiles
([field.md](field.md#the-boxes)).

## Effects made of points

Stars, dust, flames, flashes: a battle has 308 effects that are a few points in space, each drawn with the same
sprite. `include/effect/point_model.h` is the place to read about them.

- **Coordinates**: x to the right, y down, z away from the viewer, in 8.8 pixels. There is no perspective; z only
  decides what is in front.
- **Angles**: `0x100` is a full turn.
- **`obj->data`**: first the words of the state, then x, y and z of each point. `point_model_spawn` puts the points on
  a circle of radius 1 on the ground, so the zoom of a model is its radius in pixels.

An effect has two functions. `spawn_fx_…` starts it, and `fx_…` is its step, which runs once per frame and always has
the same shape:

```cpp
MODEL_BEGIN                         /* the picture of this frame */
/* for each point: */
MODEL_SCALE  MODEL_ROTATE           /* around one axis, named by the two others */
MODEL_PLACE  MODEL_DRAW_POINT
MODEL_END
/* move the state on and write it back */
```

The effects are numbered by `gEffectRoutineTable`:

| File | Effects | |
|---|---|---|
| `src/effect/fx_heroes.cpp` | 1–39 | attacks and jumps of the bros |
| `src/effect/fx_enemies.cpp` | 40–216 | hits, smoke, rocks, orbs, flames, coins |
| `src/effect/fx_flashes.cpp` | 217–308 | flashes and sparks of a hit in all colors, lightning, splashes |

The names follow a small vocabulary that says how the points are arranged: a *ring* lies on the ground, a *circle*
faces the viewer, a *hoop* is seen from the side, a *ball* tumbles, a *spray* flies apart.

## Sound

The main game has a sound driver of its own, and *Mario Bros.* uses Nintendo's. They share nothing.

### The driver of the main game

- **`src/sound/sound_driver.c`** reads the songs. It has three **players** with 12 tracks between them. A track plays
  on one of the channels of the Game Boy or on one of 8 voices of the mixer.
- **`src/sound/mixer.s`** mixes the voices, in assembly, at 15768 Hz. Two half buffers take turns: one is played by
  DMA while the other is filled.
- **`src/sound/mixer_iwram.s`** has the innermost loops. They are packed with LZ77 in the ROM, and `sound_driver_init`
  lets the BIOS unpack them to IWRAM. `tools/lz77.py` packs them for the build.

The game does not call the driver directly but `src/system/sound.cpp`.

### Songs and samples as files

A song is in `data/sound/songs/` as a score (made up, not from the game):

```text
tracks 0, 8

track0:                 @ sample
	tempo 120
	program 12
track0_loop:
	note C4, 24
	hold F#4, 12
	note G4, 12
	jump track0_loop

track8:                 @ square wave 1
	pan left 30
	note C3, 48
	end
```

A quarter note has 48 ticks. `hold` sounds until the next note, which only changes its pitch. The top of `tools/songs.py`
has all commands. To hear a song without the game, or to open it in a music program:

```sh
python3 tools/songs.py to-wav data/sound/songs/gMusic10Battle.song.txt battle.wav
python3 tools/songs.py to-midi data/sound/songs/gMusic10Battle.song.txt battle.mid
```

A sample is an ordinary WAV file. If you change one, save it as unsigned 8-bit PCM, mono. The build turns both kinds back
into the bytes of the ROM, in `build/assets/`.

### Two tables with the same numbers

| | Sound effects | Music |
|---|---|---|
| Names | `SE_*` in `include/struct/sound_ids.h` | `SONG_*` in `include/struct/songs.h` |
| Table | `gSoundTable` | `gMusicTable` |
| Player | 0, always on. Several effects can play at once, on different tracks. | 1 and 2 |
| Started with | `play_sound(id, volume)` | `music_play(slot, song, volume)`, slot 0 or 1 |

The numbers overlap: 5 is one thing as a sound and another as a song. Use the constants, and take care to use the
right ones.

**A volume of -1** means "as it is". For `play_sound` that is the volume the effects have now; any other value changes
it for all effects, not only for this one. For `music_play` it is the volume the player had before. Where that is 0,
both take the full volume. A song that is playing already is not started again.

### Mario Bros.

`src/mario_bros/m4a.c` and `src/mario_bros/m4a_1.s` are the driver of Nintendo's SDK, known from many games. Its songs
have a format of their own (`song.m4a` in `config/mario_bros/symbols.txt`), and `src/mario_bros/song_table.c` lists
them. `data/mario_bros/songs.s` has them with the SDK's names for the commands (`VOICE`, `N24, Cn3, v100`, `PATT`), which
`songs.inc` explains.

## Mario Bros. and its multiboot programs

*Mario Bros.* can be played by four consoles with one cartridge. A console without one starts in multiboot mode and
takes a program over the link cable, but only a small one. So it gets two, one after the other.

```mermaid
flowchart TD
    M["Main game"] -- "soft reset with BOOT_MARIO_BROS" --> MB["mario_bros: the classic game and the link menu"]
    MB -- "soft reset with BOOT_RESTARTED" --> M
    MB -- "all consoles have the cartridge" --> L["Battle over the link, every console runs mario_bros"]
    MB -- "multiboot library, to up to three consoles" --> B["mario_bros_boot, at 0x02000000 in EWRAM of every console"]
    B -- "receives the battle and hands it on, while Mario runs across the screen" --> BB["mario_bros_battle, at 0x02005800 in EWRAM"]
```

| Program | How it is built |
|---|---|
| `mario_bros` | C, linked to its place at the end of the ROM |
| `mario_bros_boot` | C, compiled without optimization like the original. `mb_link_copy_boot_program` copies it to EWRAM and writes its parameters into it; the first console runs it as well. |
| `mario_bros_battle` | the same source as `mario_bros`, compiled again with `BATTLE_PROGRAM` defined. Only the few files in `src/mario_bros_battle/` are its own: start code, `main`, songs and voices. |

If you change a file in `src/mario_bros/`, check both programs that are made of it. The two small ones are linked
first and put into `mario_bros`, and that one into the ROM of the main game.
