# Contributing

The code is complete: every function is C++ or C (or, where the original was, assembly), and the build gives the
original ROM. What is left is to make it read better, the way its developers would have written it: names,
types, comments, structure. This page says how to change something without breaking the match, and which
style the code follows.

## Ground rules

1. **Nothing of the game in the repository.** Never commit the ROM, extracted graphics, music or text, binary
   blobs, hex dumps of data or the original assembly. `asm/` is generated from your ROM by `configure.py` and
   ignored by git (only `asm/macros.inc` is tracked); the server rejects pushes that contain any of it.
2. **The ROM stays identical.** After every change `tools/bin/ninja` has to print `mlss.gba: OK (fa2314c2…)`.
   If you changed anything in `config/`, `tools/bin/ninja expected` has to be OK as well.
3. **No tricks to force a match.** No inline assembly, no `register` variables, no `asm("")`, no macro or helper
   function that is only there for the compiler. `volatile` is for registers, DMA sources and what an interrupt
   changes. If something matches only in an odd form, a type or a call nearby is wrong:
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
- **Constants** for ids, states, flags and sizes: an enum or `#define` in the header of the thing they belong
  to, once.
- **Truth values** are `bool` with `true` and `false`.
- **Fixed-point numbers**: positions and speeds are 24.8 (0x100 is one pixel). `pos / ONE_PIXEL` are the whole pixels, `16 * ONE_PIXEL` is a distance on the map; speeds and scales are plain numbers.
- **Control flow** with `if`, `switch`, loops and early `return`. No `goto`.
- **Repetition**: steps with a body of their own that stand several times in a file go into a plain `static` function, if
  every place still matches with it. The compiler copies small functions into their callers by itself, so `inline` is not
  needed. If they do not match, the original had them written out or in a macro. We have a macro only for what
  the ROM repeats dozens of times: [docs/matching.md](docs/matching.md) lists them with the proof for each.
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
- `config/pool_numbers.txt` lists literals that look like addresses and are numbers. A variable whose address the source
  gives as a number (`gObjLists`) has the flag `fixed` in `config/symbols.txt`.
- *Mario Bros.* (`src/mario_bros`) is a program of its own with its own `config/mario_bros/symbols.txt`: its names are
  independent of those of the main game, and it shares only a few headers with it (`global.h`, `gba/`, `agb/`, the link port). A
  symbol of kind `number` there is no address but a number that the linker gives (Nintendo's sound driver asks for
  the address of the symbol).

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
| `configure.py` | Generates `asm/` from `baserom.gba` and writes `build.ninja`, linker scripts, `objdiff.json` (runs again by itself when `config/` changes) |
| `tools/asmdiff.py FUNC` | Your source against the original, instruction by instruction. Methods as `Class::method` |
| `tools/check_unit.py UNIT` | One file: is the ROM still identical with it? |
| `tools/rename.py OLD NEW` | Renames a function, table or variable everywhere (a method: by hand, in the source and in `config/symbols.txt`) |
| `tools/check_rom.py ROM` | SHA-1 check; on a mismatch names the first misplaced function and the first differing byte |
| `tools/lz77.py` | Packs code that the original has LZ77-compressed (`PACKED_CODE` in `configure.py`: the mixer's inner loops, `src/sound/mixer_iwram.s`) |
| `tools/disasm.py` | The disassembler behind `asm/`; `tools/disasm.py FUNC` prints one function |
| `tools/progress.py`, `tools/progress_svg.py` | Summary of `build/report.json`, and the pictures of the README |
