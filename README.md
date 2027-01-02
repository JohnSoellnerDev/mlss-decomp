# Mario & Luigi: Superstar Saga (GBA) – decompilation

A matching decompilation of *Mario & Luigi: Superstar Saga* for the Game Boy Advance, European
release (`A88P`, English/French/German/Spanish/Italian). The game was written in C++, and so is the code here (its
libraries and the second program on the cartridge are C). It compiles, with the compiler the game was built with
(the GCC 2.95 of Nintendo's GBA SDK), to a ROM that is byte-for-byte identical to the original.

![Code](https://git.johnsoellner.me/swoopy/mlss/raw/branch/progress/badge-code.svg) ![Functions](https://git.johnsoellner.me/swoopy/mlss/raw/branch/progress/badge-functions.svg) ![Complete units](https://git.johnsoellner.me/swoopy/mlss/raw/branch/progress/badge-complete.svg)

![Progress: the share of the code that matches the original, and a map of all source files](https://git.johnsoellner.me/swoopy/mlss/raw/branch/progress/progress.svg)

![Progress over time: the share of matched code and the fuzzy match after every push](https://git.johnsoellner.me/swoopy/mlss/raw/branch/progress/history.svg)

The code is complete: all of it is C++ or C, or assembly where the original was assembly. The work now is to make it read
the way its developers would have written it. CI rebuilds the ROM and redraws the pictures after every push; every block of
the map is one source file, its area the size of its code.

The data is there as well, as far as it is ours to give. Variables and tables are defined in the source file that owns them,
with their types: `Attack gMarioSoloAttacks[] = { … }`. What stands between the braces is the game's, and comes from your
ROM: `configure.py` writes it to `data/`, the tables as rows of numbers and names, scripts, texts and songs as text, samples
as WAV files, pictures as PNG files, palettes as JASC-PAL and sprites as JSON, and every layer of a map as a file of its own.
`tools/songs.py` exports the songs as MIDI or sound, `tools/preview_sprite.py` shows the sprites in motion,
`tools/render_map.py` draws a room, and `tools/tiled_map.py` opens it in [Tiled](https://www.mapeditor.org) and reads it
back. `tools/preview_all.py previews/` exports all songs, sprites and maps at once. All addresses in the data are names, and no piece of the ROM is copied that would hide one. So **code and data can
move**: a ROM with nearly 12,000 gaps between its functions and tables plays the same as the original.

The cartridge holds two programs, and both are here. *Mario Bros.*, the arcade game that comes with the main game, lies
at the end of the ROM (08F50000 to 08FDF73C) and has its own start code, heap, sound driver and link library. It is
started like a cartridge of its own and is also what the console sends to others over the link cable. The build
links it first and puts it into the ROM of the main game.

*Mario Bros.* in turn holds two small programs for consoles without a cartridge. One is sent first and receives the other, the
battle, while Mario runs across its screen. The battle is built from the source of *Mario Bros.* a second time, with
`BATTLE_PROGRAM` defined. Both are linked first and put into *Mario Bros.*.

This repository contains **nothing of the game**: no ROM, no graphics, music or text, and none of
its code. The original assembly that the source is compared against, and the values of the tables, are generated from your own
copy of the game when you configure the build.

| ROM | SHA-1 |
|---|---|
| `baserom.gba` (Mario & Luigi - Superstar Saga (Europe) (En,Fr,De,Es,It)) | `fa2314c2fbe0db1ab17175f8be7cceb0ab084efc` |

## Building

Linux (x86-64) with a C compiler, `make`, `curl`, `git`, `xz`, `unzip` and Python 3.

```sh
tools/setup.sh                 # agbcc, agbcp, binutils, ninja, objdiff, capstone into tools/ (a few minutes, once)
cp /path/to/your/rom.gba baserom.gba
python3 configure.py           # the first time also writes asm/ and data/ from the ROM (up to a minute)
tools/bin/ninja                # builds mlss.gba and checks it: "mlss.gba: OK (fa2314c2…)"
```

Other targets: `tools/bin/ninja expected` links the original assembly alone (also has to be
OK), `tools/bin/ninja report` writes the progress report `build/report.json`,
`tools/progress.py` summarizes it.

## How it is put together

| Path | Contents |
|---|---|
| `src/battle/` | The battles: their task and turns, the HUD, damage and statuses, backgrounds, results and level ups |
| `src/battle/bros/` | What the bros do in a battle: dodging, solo attacks, bros attacks, items, running away |
| `src/battle/enemies/` | The attacks of the enemies and bosses, one file for each or for a few related ones |
| `src/field/` | The field: rooms, maps, objects, blocks, the camera |
| `src/field/bros/` | Mario and Luigi on the map: walking, jumping, their hands and hammers, the moves they make together |
| `src/field/enemies/` | The enemies that walk about on the map |
| `src/effect/` | Effects made of points and models: stars, dust, flames, flashes |
| `src/gfx/` | Sprites, the canvas, palettes, screen wipes, tiles, 3D models |
| `src/menu/` | Title screen, file select, pause menu, shops, options, save menu, credits, debug menu |
| `src/text/` | Text boxes and layers, emotes, the text printer |
| `src/script/` | The script interpreters of field, battle and menu, and their commands |
| `src/minigame/` | The mine cart game (and an older version nothing starts), Barrel, Border Jump, Chuckola Bounce, The Star 'Stache Smash |
| `src/system/` | Start, main loop, interrupts, hardware, heap, tasks, link cable, saving, sound as the game uses it |
| `src/math/` | Fixed point, vectors and matrices, splines, random numbers |
| `src/sound/` | The sound driver |
| `src/agb/`, `src/libc/`, `src/libgcc/` | Libraries: BIOS calls, newlib, the compiler's helpers |
| `src/mario_bros/` | The second program: the classic game, the battle for up to four players, the link cable, Nintendo's sound driver (`m4a.c`) and multiboot library |
| `src/mario_bros_battle/` | The battle for consoles without a cartridge: only the files that differ from those in `src/mario_bros/` |
| `src/mario_bros_boot/` | The program that such a console gets first: it receives the battle |
| `include/` | One header per source file at the same path; `include/struct/` has the structs that many of them share, `include/gba/` the hardware. |
| `config/units.txt` | The source files in ROM order with the address ranges of their code, their data and their variables. |
| `config/symbols.txt` | Names of functions, data and RAM variables with their addresses, and what the data in `data/` is. |
| `config/mario_bros/`, `config/mario_bros_battle/`, `config/mario_bros_boot/` | The same two files for *Mario Bros.* and its two small programs, whose variables lie at the same addresses in RAM. |
| `configure.py` | Writes `build.ninja`, the linker script and `objdiff.json`, and `asm/` and `data/` when `config/` changed. |
| `asm/UNIT/FUNC.s` | The original assembly of every function: what the source is compared against. Generated from `baserom.gba` by `configure.py` and not part of the repository. |
| `data/` | The data of the game: `data/UNIT/TABLE.inc` has the rows of a table that `src/UNIT.cpp` defines, the other files are scripts, texts, pictures, palettes, sprites, maps and sounds ([docs/data_formats.md](docs/data_formats.md)). Generated like `asm/` and not part of the repository. |
| `tools/` | Toolchain setup, compiler wrapper, ROM check, `asmdiff.py`, `rename.py`, `disasm.py` and `extract.py`, which generate `asm/` and `data/`, and tools to see, hear and edit the data: `songs.py`, `preview_sprite.py`, `render_map.py`, `tiled_map.py`, and `preview_all.py` for everything at once. |

The original names of files, functions and variables are not known. The borders of the files are: the compiler
puts the small functions of a file at its end, in the reverse order of the source, and so every such run in the
ROM closes one original file.

## Documentation

| Document | What it explains |
|---|---|
| [docs/architecture.md](docs/architecture.md) | How the game starts, its memory, its tasks, and what happens in one frame. Start here. |
| [docs/field.md](docs/field.md) | Rooms, objects, the ground they stand on, and the enemies on the map |
| [docs/battle.md](docs/battle.md) | The objects of a battle, motion, attacks, damage and statuses |
| [docs/scripts_and_engine.md](docs/scripts_and_engine.md) | Scripts and flags, texts, sprites, effects, sound, and the programs of *Mario Bros.* |
| [docs/data_formats.md](docs/data_formats.md) | The files in `data/`: what they are, and how to see, hear and edit them |
| [docs/curiosities.md](docs/curiosities.md) | The bugs of the original, and what its developers left unused |
| [docs/matching.md](docs/matching.md) | The habits of the compiler, for writing code that matches |

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md) for the workflow and the style, and [docs/matching.md](docs/matching.md)
for the habits of the compiler: change something in `src/`, check it with `tools/asmdiff.py FUNC` (`MATCH`), then
check that the ROM is still identical.

The numbers and pictures come from [objdiff](https://github.com/encounter/objdiff): `tools/bin/ninja report`
writes `build/report.json`, `tools/progress.py` summarizes it and `tools/progress_svg.py` draws the pictures (the
Gitea workflow `.gitea/workflows/progress.yml` publishes them on the `progress` branch, together with
`history.json`, the numbers of every run).

## Use of AI

Most of the code in this repository was written with the help of AI models (Claude, by
Anthropic), working function by function under a human who coordinates the work and reviews
what goes in. The rule for what counts as decompiled does not change with that: a function is
only done when the compiled code is byte-for-byte identical to the original, which the build checks
for the whole ROM. Names, comments and struct layouts are educated guesses and can be wrong;
corrections are welcome.

## Thanks

[pret](https://github.com/pret) for agbcc and the conventions this project follows, notyourav for its C++
compiler, encounter for objdiff.
