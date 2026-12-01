# Mario & Luigi: Superstar Saga (GBA) – decompilation

A matching decompilation of *Mario & Luigi: Superstar Saga* for the Game Boy Advance, European
release (`A88P`, English/French/German/Spanish/Italian). The C code here compiles, with the
same compiler the game was built with (agbcc, from Nintendo's GBA SDK), to a ROM that is
byte-for-byte identical to the original.

![Code](https://git.johnsoellner.me/swoopy/mlss/raw/branch/progress/badge-code.svg) ![Functions](https://git.johnsoellner.me/swoopy/mlss/raw/branch/progress/badge-functions.svg) ![Complete units](https://git.johnsoellner.me/swoopy/mlss/raw/branch/progress/badge-complete.svg)

![Progress: the share of matched code, the code split into matched C, drafts and code not started yet, and a map of all code units](https://git.johnsoellner.me/swoopy/mlss/raw/branch/progress/progress.svg)

![Progress over time: the share of matched code and the fuzzy match after every push](https://git.johnsoellner.me/swoopy/mlss/raw/branch/progress/history.svg)

The bar and the map split the code three ways: green is C that compiles to the original
instructions, blue is C that does the same but does not match yet (a `NONMATCH` draft; the ROM
still gets the original assembly for it), gray is code nobody has started. Every block of the
map is one code unit, its area the size of its code. CI redraws the pictures after every push
and adds a point to the history.

This repository contains **nothing of the game**: no ROM, no graphics, music or text, and none of
its code. The original assembly that the C is compared against is generated from your own copy
of the game when you configure the build.

| ROM | SHA-1 |
|---|---|
| `baserom.gba` (Mario & Luigi - Superstar Saga (Europe) (En,Fr,De,Es,It)) | `fa2314c2fbe0db1ab17175f8be7cceb0ab084efc` |

## Building

Linux (x86-64) with a C compiler, `make`, `curl`, `git`, `xz`, `unzip` and Python 3.

```sh
tools/setup.sh                 # agbcc, binutils, ninja, objdiff, capstone into tools/ (a few minutes, once)
cp /path/to/your/rom.gba baserom.gba
python3 configure.py           # the first time also disassembles the ROM into asm/ (about a minute)
tools/bin/ninja                # builds mlss.gba and checks it: "mlss.gba: OK (fa2314c2…)"
```

Other targets: `tools/bin/ninja expected` links the original assembly alone (also has to be
OK), `tools/bin/ninja report` writes the progress report `build/report.json`,
`tools/progress.py` summarises it.

## How it is put together

| Path | Contents |
|---|---|
| `src/UNIT.c` | Decompiled C. Functions that are not decompiled yet are pulled in from `asm/` with `ASM_FUNC`; C that does not match yet sits in a `NONMATCH` block, and the ROM gets the original assembly for it. |
| `asm/UNIT/FUNC.s` | The original assembly of every function, one file each: the target the C is compared against. Generated from `baserom.gba` by `configure.py` and not part of the repository. |
| `include/` | Headers (`global.h`, GBA hardware in `gba/`). |
| `config/units.txt` | The code units (one object file / source file each) with their ROM ranges. Everything between them is data and still comes from `baserom.gba`. |
| `config/symbols.txt` | Names of functions, data and RAM variables with their addresses. |
| `configure.py` | Writes `build.ninja`, the linker script and `objdiff.json`, and `asm/` when `config/` changed. |
| `tools/` | Toolchain setup, compiler wrapper, ROM check, `asmdiff.py`, `rename.py`, `new_c_unit.py`, the disassembler that generates `asm/`. |

The units are named after their start address (`code_08017A00`) for now: the game's real source
files are not known yet, so the code is cut into pieces of about 6 KB. When the original file
boundaries are found, units get split and renamed.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md) for the workflow:
pick a function in `asm/`, write C in `src/` until `tools/asmdiff.py FUNC` says `MATCH`, then
check that the ROM is still identical.

Progress is measured with [objdiff](https://github.com/encounter/objdiff):
`tools/bin/ninja report` writes `build/report.json`, `tools/progress.py` summarises it and
`tools/progress_svg.py` draws the pictures and badges at the top of this page (the Gitea
workflow `.gitea/workflows/progress.yml` publishes them on the `progress` branch, together with
`history.json`, the numbers of every run).

## Use of AI

Most of the C code in this repository was written with the help of AI models (Claude, by
Anthropic), working function by function under a human who coordinates the work and reviews
what goes in. The rule for what counts as decompiled does not change with that: a function is
only done when the compiled C is byte-for-byte identical to the original, which the build checks
for the whole ROM. Names, comments and struct layouts are educated guesses and can be wrong;
corrections are welcome.

## Thanks

[pret](https://github.com/pret) for agbcc and the conventions this project follows, encounter
for objdiff.
