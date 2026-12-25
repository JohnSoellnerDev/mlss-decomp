# Contributing

The code is complete: every function is C (or, where the original was, assembly), and the build gives the
original ROM. What is left is to make it read better, the way its developers would have written it: names,
types, comments, structure. This page says how to change something without breaking the match, and which
style the code follows.

## Ground rules

1. **Nothing of the game in the repository.** Never commit the ROM, extracted graphics, music or text, binary
   blobs, hex dumps of data or the original assembly. `asm/` is generated from your ROM by `configure.py` and
   ignored by git (only `asm/macros.inc` is tracked); the server rejects pushes that contain any of it.
2. **The ROM stays identical.** After every change `tools/bin/ninja` has to print `mlss.gba: OK (fa2314c2…)`.
   If you changed anything in `config/`, `tools/bin/ninja expected` has to be OK as well.
3. **No tricks to force a match.** No inline assembly, no `register` variables, `asm("")` or dummy variables: there
   are none, and none are needed. `volatile` is for registers, DMA sources and what an interrupt changes. A few
   leftovers have a comment: `goto`s, `do { } while (0)`, and two macros that read a byte again through `volatile`
   (`popple.c`, `blooper_sand_cheep.c`). If a nicer version does not match after a few attempts, leave the old one.

## Changing a function

```sh
tools/setup.sh && python3 configure.py    # once, see README.md
$EDITOR src/battle/damage.c
python3 tools/asmdiff.py bro_attack_hit   # one function: MATCH, or a diff of the instructions
tools/bin/ninja                           # everything: mlss.gba: OK
```

In the diff `-` is the original and `+` your version; offsets are relative to the start of the function, calls
show the called symbol. `asm/UNIT/FUNC.s` has the original of every function. If your version does the same
but comes out differently, [docs/matching.md](docs/matching.md) lists the compiler's habits.

`-Werror -Wimplicit` is on: every function needs a prototype, and it belongs into the header of the file that
defines the function.

## Style

`.clang-format` has the layout; run `clang-format -i` on the files you changed. What it does not decide:

- **Paragraphs**: a blank line separates the steps of a function: after the declarations, around an `if`, a loop or
  a `switch` that takes several lines, between the cases of a `switch` (unless every case is a line or two), after an
  early `return` or `break`, and where a run of assignments or calls turns to something else. A value stays with the
  lines that use it at once. Paragraphs of 3 to 8 lines read best.
- **Braces**: all branches of an `if` or none. None only if every condition and every branch is a single line. A
  `case` has braces only if it declares something.
- **Groups**: in lists of macros, members and prototypes a blank line separates what does not belong together. A
  comment that is too long to stand behind a line goes above it.
- **Sections**: a long file has headings (`/* ====`) where its subject changes. The code follows the order of the ROM,
  so a subject can come up twice; the short steps often stand together at its end.

And:

- **One struct for one kind of object**, in `include/struct/` (or in the header of the module that owns it).
  No casts between two views of the same memory: what differs from user to user is a named union
  (`obj->u.bro`, `actor->work`). Flags are bit fields in their struct.
- **Names**: functions `module_verb_object` in snake_case, states of a state machine by what happens in them
  (`splash_bros_low_drop`), types `CamelCase`, fields `camelCase`, globals `gCamelCase`, macros and enum
  constants `UPPER_CASE`. A field whose meaning nobody knows is `unkXX` with its offset; that is better than a
  wrong name.
- **Constants** for ids, states, flags and sizes: an enum or `#define` in the header of the thing they belong
  to, once.
- **Truth values** are `bool` with `true` and `false`. A `bool` that is passed as an argument needs the type
  `BoolArg` in the prototype (`include/struct/stack_arg.h`), because C++ passes it as a byte.
- **Fixed-point numbers**: positions and speeds are 24.8 (0x100 is one pixel). Use the macros that convert them.
- **Control flow** with `if`, `switch`, loops and early `return`. No `goto`.
- **Repetition** goes into a `static inline` function or a macro in the module's header. Which of the two
  matches, the compiler decides.
- **Comments** say what one cannot see in the code: units, the reason for an order, what a value means. Above
  a function one or two sentences are enough; the file starts with what it is about.
- **Bugs of the original** stay, with a comment that says so.

## Names and symbols

- `config/symbols.txt` gives every function, table and RAM variable its name and address.
  `python3 tools/rename.py OLD NEW` renames one everywhere (`config/`, `asm/`, `src/`, `include/`).
- RAM variables are not defined in C: declare them `extern`; the linker puts every symbol of
  `config/symbols.txt` that no object defines at its address. Data in ROM is still taken from the ROM as well.
- `asm/` is written from `config/symbols.txt`, so edits in it are overwritten. When C and assembly name the same
  address differently (`gUnk_0300240C` and `gScene+0x200`), give the struct its size
  (`03002200 gScene ram size=…`) and remove the symbol in between, then run `python3 configure.py`.
- Routines that are copied to RAM lie in blocks and are called as `base + (routine - block)`. The first routine
  and its block have one address and two names: `dup=NAME` in `config/symbols.txt` gives the second one. The end
  of a block is the start of the next routine and gets its name with `end=NAME`. A symbol of kind `label` is a
  place inside a function that other code refers to.
- `config/pool_numbers.txt` lists literals that look like addresses and are numbers.
- *Mario Bros.* (`src/mario_bros`) is a program of its own with its own `config/mario_bros/symbols.txt`: its names are
  independent of those of the main game, and it shares only a few headers with it (`global.h`, `gba/`, `agb/`, the link port). A
  symbol of kind `number` there is no address but a number that the linker gives (Nintendo's sound driver asks for
  the address of the symbol).

## Files

`config/units.txt` lists the source files in ROM order with their address ranges. The order of the functions in
a file is their order in the ROM, and a file cannot skip a piece in between. The names and borders of the
original files are unknown: the borders here are drawn where the subject changes, and never through a group of
functions that is interleaved in the ROM. A run of very short functions in the reverse order of the code before
it is probably the end of an original file: inline functions, which the compiler emitted last.

Some code was assembly in the original: the start code with the interrupt handler, the ARM routines that are copied
to RAM (drawing, palettes, text, arithmetic), the BIOS calls, the libgcc helpers written in assembly, parts of the
sound driver and the Thumb-to-ARM veneers. Those files are `src/UNIT.s`. Everything a compiler produced stays C.
Inline assembly exists only in two macros that come from Nintendo's SDK, `SystemCall(n)` and `DMA_WAIT_NOPS()`
in `include/gba/gba.h`.

`src/libc`, `src/libgcc`, `src/agb`, and in `src/mario_bros` the sound driver (`m4a.c`) and `multiboot.c`, are library
code; they keep the style they came with, `goto`s included. `m4a.c` was compiled with an older version of the compiler:
the first line of a file (`/* agbcc: … */`) gives the options that are special to it.

## Tools

| Tool | Purpose |
|---|---|
| `tools/setup.sh` | Installs agbcc, binutils, ninja, objdiff-cli and capstone (for the disassembler) into `tools/` |
| `configure.py` | Generates `asm/` from `baserom.gba` and writes `build.ninja`, linker scripts, `objdiff.json` (runs again by itself when `config/` changes) |
| `tools/asmdiff.py FUNC` | Your C against the original, instruction by instruction |
| `tools/check_unit.py UNIT` | One file: is the ROM still identical with it? |
| `tools/rename.py OLD NEW` | Renames a symbol everywhere |
| `tools/split_unit.py UNIT ADDR…` | Splits a file at function addresses |
| `tools/check_rom.py ROM` | SHA-1 check; on a mismatch names the first misplaced function and the first differing byte |
| `tools/lz77.py` | Packs code that the original has LZ77-compressed (`PACKED_CODE` in `configure.py`: the mixer's inner loops, `src/sound/mixer_iwram.s`) |
| `tools/disasm.py` | The disassembler behind `asm/`; `tools/disasm.py FUNC` prints one function |
| `tools/progress.py`, `tools/progress_svg.py` | Summary of `build/report.json`, and the pictures of the README |
