# How the compiler turns the source into code

The game was written in C++ and compiled with GCC 2.95 for Thumb (`agbcp`, the C++ compiler that belongs to agbcc):
`-O3 -funroll-loops -mthumb-interwork -fno-rtti -fno-exceptions`. *Mario Bros.* and the sound driver are C, compiled
with agbcc and `-O2`; the small program that receives its battle was not optimized at all (`-O0`). The source here has
to come out as exactly the original instructions. This page lists what we learned about the compiler: read it when a
change you made should do the same thing but `tools/asmdiff.py` shows a difference.

**The most natural form is the right one.** Nearly every trick that this code once needed (macros, helper
functions, copies in local variables, `do { } while (0)`) made up for something else that was wrong: a type, a
missing call, the order of two functions, or C instead of C++. When something only matches in an odd form, look for
that first.

## What shows that it was C++ with -O3

- Tables of virtual functions, destructors with the hidden argument that says whether to free the object, and
  `operator new` with arguments (the heap and a tag).
- `bool` is one byte: a caller narrows the result of a function that returns one, and a `bool` argument is a byte
  on the stack.
- Bit fields are compared in place (`movs r0, #0x60; ands r0, r1; cmp r0, #0x20`), as only the C++ front end does it.
- The end of every file has its small functions in reverse order: the mark of `-O3`, see the next section.

## Small functions: order, calls, copies

With `-O3` the compiler treats every small function as if it were `inline`. This explains most of what looks strange in
the ROM.

- **Order.** Functions above the limit are written where they stand in the source. The small ones follow at the end
  of the file, in the reverse order of the source. A run of small functions in the ROM therefore marks the end of an
  original file, and `config/units.txt` is divided there.
- **The limit** is about `8 * (8 + parameters)` instructions, counted before the optimization. A function right at the limit can
  change sides with one statement more or less.
- **Calls.** A small function that is defined *above* its caller is copied into it. One that is defined *below* is
  called with `bl`. So the order of the definitions decides, and the ROM shows it: when the code of a small function
  stands inside another one of the same file, the source called it and defined it further up.
- **Statics.** A `static` function whose calls were all copied is not in the ROM. Repeated steps with a body of their own
  are plain `static` functions here if every place matches with them. If the places only match when they are written out, they
  stay written out: then it was a macro or a copy.
- **What a copied function changes.** Its parameters and locals are variables of their own, even where nothing is left of
  them. All arguments are worked out before the body starts. A parameter that points to a local of the caller makes the
  code go through the pointer, which a macro does not. If none of this is in the ROM, there was no function.
- `static inline` stays only where the function is too big to be copied without it and the ROM has the copies
  (`clip_line_end` in `src/gfx/canvas.cpp`, `aim_off_bros` in `src/battle/enemies/popple.cpp`), or where headers share it.
- A result that is tested at once (`if (!f()) return;`) leaves the test in the code when `f` was copied. Two places that end in
  the same `return false` without such a test were written out.
- Constructors and destructors of base classes are small functions like all others.
- **Getters and setters.** When *every* place that uses a certain value needs the same locals for it, the class had a small
  member function: `target->aim_x()`, `obj->set_peak(40)`. The arguments of the call around it are then worked out first, which the
  locals imitated. Check it both ways: a getter that breaks some of the places was not there (`baseX / ONE_PIXEL` is written out).
- The two ends of a path share one `s32`: `(s16)obj->targetX` and `obj->targetX >> 16`. A union breaks every file that has them, and
  getters the three functions that step along the path.
- Even an inline function that a file never calls can move registers in it, when its body calls a routine in fast RAM. So the
  header it stands in matters: `parabola_top` belongs to the heroes' moves, not to `Actor`.

## Macros that the original had

Nintendo's own library for the GBA consists of them (`CpuFill16`, `DmaCopy32`, `OAM_Y`, `RGB`, in `include/gba/`), and the game
had some of its own. For the compiler a macro is the same as the line written out; what gives it away is that a line stands in
the ROM dozens or hundreds of times, always the same, and was no function. The second half can be tested: take the macro away,
put an inline function with the same body in its place, and count how many of the functions that use it still match. With the
macros all of them do. Without:

| Macro | Uses | Functions with it | No longer match as a function |
|---|---:|---:|---:|
| `IN_PLAY`, alone and in the `HERO_` macros | 910 | 435 | 402 |
| `HERO_GO_TO`, `HERO_GO_HOME` | 149 | 98 | 97 |
| `HERO_JUMP_TO` | 66 | 61 | 61 |
| `HERO_PLAY` | 298 | 234 | 233 |
| `HERO_ACT` | 58 | 48 | 48 |
| `HERO_WALK` | 132 | 80 | 80 |
| `HERO_STAND_STILL` | 29 | 28 | 27 |
| `MODEL_BEGIN` | 308 | 308 | 195 |
| `MODEL_SCALE` | 154 | 154 | 85 |
| `MODEL_ROTATE` | 298 | 159 | 77 |
| `MODEL_PLACE` | 300 | 300 | 300 |
| `MODEL_DRAW_POINT` | 308 | 308 | 198 |
| `MODEL_END` | 308 | 308 | 308 |
| `DIV` | 639 | 281 | 210 |
| `MOD` | 41 | 18 | 13 |
| `MEM_COPY` | 77 | 41 | 39 |
| `ARCHIVE_ENTRY` | 37 | 23 | 22 |
| `RESULT_LABELS` | 21 | 2 | 2 |
| `TILE_ROUTINE` | 28 | 3 | 3 |
| `CANVAS_ROUTINE` | 11 | 9 | 9 |
| `MUSHROOM_BONUS` | 4 | 2 | 1 |
| `ROOM` | 182 | 82 | 24 |
| `MENU` | 71 | 29 | 5 |

Where several forms of the function were possible (`bool` or `u32`, pointers or references), the table has the best one.

- **Why they differ.** All arguments of a function are worked out before its body starts, and a constant among them is put in at its
  place of use. So in a copied function a long constant, such as the number of a sprite, is loaded after the other arguments of
  the call it ends up in. In the ROM it is loaded first, which happens only where it stands in the call itself.
- **They do not look at what they are given.** `HERO_ACT(mario, …)` asks whether Mario is Mario (`part->id == PART_ID_MARIO`) and
  has an animation of Luigi for the other case. 14 effects turn their model by an angle of 0, with both multiplications. Nobody
  writes this by hand.
- **They work out an argument twice.** `flee_stumble` rolls its random number once for the test against 0 and once more for the
  division. That is what becomes of a call in a macro that uses its argument twice. (A single place, so it is written out.)
- `DIV`, `MOD`, `MEM_COPY`, `TILE_ROUTINE` and `CANVAS_ROUTINE` call a routine in the copy of its block in fast RAM:
  `((s32 (*)(s32, s32))((u32)gSqrt + (iwram_div - math_routines)))(num, den)`. The ROM works out this address at each call. The
  first routine of a block has no such sum: `gSqrt` and `gMemFill` are pointers to functions, called as such.
- `FRAME_ROUTINE` (`src/minigame/dialog_window.cpp`) and `ROPE_ROUTINE` (`src/minigame/border_jump.cpp`) are `CANVAS_ROUTINE` for the
  blocks of the text window and the rope. Each has only two uses and was not tested as a function; they are macros so that the
  three look the same.
- `MUSHROOM_BONUS` has few uses, but it is a sum of four products that stands in full in both branches of a `?:`, in two files. In
  one of the two functions it can be an inline function, in the other it cannot. The macro fits both.
- `ROOM` and `MENU` are the least certain. `parent` is a `Task *`, and the scripts want the room or the menu that it is. A local for
  it does not match in 36 of the 39 functions that use it more than once, because the ROM loads it again each time; a second name
  in a union does not, either: a store through any pointer could change it then. A `parent` of the right type would match, but the
  field stands in `Task`, the base of them all, and a menu script has owners of five classes.

The names are ours, nobody knows the original ones. Where one macro ends and the next begins is a guess, too: the code only shows
that the lines belong together.

Do not add a macro because it is handy. It needs about 20 uses, and the test above has to fail for the function.

Everything else that was a macro here at first is written out. Where many places seem to need one, look for the simpler form first:

- `(-3 * from + 3 * to) * step` stays as it is, `(to * 3 - from * 3) * step` becomes `(to - from) * 3 * step`.
- A file that starts with a table of `u32` offsets is an array of `u8`: `data + ((u32 *)data)[i]`. With a `u32` array and
  `data[i]` the address is put together in another way.
- Nested calls, `DIV(MOD(value, 100), 10)`, work out the address of the outer routine first. No pointer variables are needed for it.

## Types

- A parameter or local of 8 or 16 bits is narrowed when it is set (`lsls #24; lsrs #24` unsigned, `asrs` signed). A cast such as
  `(s16)x` in the middle of an expression mostly means that `x`, or the field it comes from, has the wrong type.
- `ldrsh`/`ldrsb` means the field is signed, `ldrh`/`ldrb` unsigned. The compiler reads a field again with its own
  sign: a halfword that is tested sign-extended and then updated as unsigned is a plain `s16` field.
- A cast inside a comparison means that the value was a variable with a type: `s32 roll = rand_below(100, …); if (weight <= roll)`.
- A cast in an argument mostly means that the parameter has the narrower type in the prototype. The caller narrows it.
- Arithmetic on a narrow variable is a compound assignment: `c <<= 8; c |= *++text;`, `width /= 2;`.
- The arguments of the script commands are `s32 *args`, all signed.
- Comparisons with the length of a table are unsigned because `sizeof` is: `i < sizeof table / sizeof table[0]`.
- A table that seems to begin one entry too early (`table[i + 1]` everywhere) has the wrong address in
  `config/symbols.txt`.
- An `enum` as the result of a function is narrowed like a `bool` when its values fit into a byte.
- Indexing an array of structs (`&entries[i]`) and `base + i * size` give different code. The same for `p[i]` and `*(p + i)` of
  differently typed pointers: the operands of the addition swap.
- For an array, `a->wait[i]` and `*(a->wait + i)` differ as well: the second adds the index to the address before the offset of the
  member. Whoever wrote the objects and enemies of the field used the second form throughout (`*(room->entries + broIndex)`,
  `*(params->homeSpeed + ai->index)`), the battle and the base functions in `enemy_modes.cpp` have the first.
- The records of a room's objects and zones are not aligned. They were put together from bytes by hand,
  `(header[7] << 8) | header[6]`: for a packed `u16` or a bit field the compiler loads the lower byte first.
- Every struct is aligned to 4 bytes. One that is smaller than a word needs `__attribute__((packed))`, or its `sizeof` is
  rounded up.
- What is read from a `union` may have been changed by any store, so it is read again after every one. Do not add a union to
  avoid a cast.
  The exception is a list whose entries the ROM reads again anyway: `Room::entries`, whose first two are `bros`.
- Memory and data of no certain type are `void *` (what `heap_alloc_block` returns, the cells of a picture, the lists of sprites and
  palettes). `agbcp` turns them into other pointers without a cast because of `-fpermissive`. The code relies on that only for
  `void *`: a number that becomes a pointer, or a pointer to something else, has a cast.
- Routines that are copied into fast RAM are blocks with a start and an end, `math_routines[]` and `math_routines_end[]`: their
  difference is the size, without a cast.
- A global that is addressed by its number (`((ObjListHead *)0x0203FFB8)`) may be changed by a store through any pointer, one that
  is addressed by its symbol may not when the pointer is the first parameter. Such a variable has
  the flag `fixed` in `config/symbols.txt`.

## Bit fields

- They are laid out from bit 0 upwards. The base type decides about the code: `u32 x : 3` is read with two shifts, `u8 x : 3` with
  a mask. Try `u8`, `u16` and `u32` per field.
- `flags &= ~8` on a `u8` narrows the constant (0xF7), an assignment to a bit field keeps it as an int (-9). Two masks in a row
  on one byte are two assignments.
- A mask with the upper half set although the value is a halfword (`ldr r0, =0xFFFFF000; ands; strh`) is an assignment to a bit
  field of a `u16`.
- A constant or a copied field in place: `flags = (flags & ~A) | B` in one statement is one load and one store.
- Conditions on neighboring fields are merged into one test of the byte or word: `!a.hold && !a.hidden`, and also
  `a->x != b->x || a->y != b->y` on two `s16`. A mask over several fields in the original is such a condition.
- A bit set from a comparison is assigned directly: `sprite->mirror = span[0] >= span[1];`.
- The base type also decides whether a field can be copied in place (`front->hitOnce = obj->hitOnce` needs `u8`).
- Bit fields stand directly in their struct. None of them needs a struct of its own or `packed`.
- `field = !field` and `field ^= 1` differ. `x % 2` and `x & 1` stored into a bit field differ as well.

## Expressions

- Assignments are expressions, and the original used them so: `a->x = b->x = value`, `f(x = y)`,
  `sprite->animSpeed = enemy->animSpeed = wander->animSpeed[pick = rand_below(4, mt19937_next())]`. If an address is worked out before a value although the source
  has the value first in a variable, put the assignment into the expression.
- This also explains casts: `peak = obj->arcHeight = arc_through_peak(…)` narrows the value to the type of the field and goes on with it.
- Fields set to one value from the last to the first were a chain: `s->prio0 = s->prio1 = s->prio2 = s->prio3 = 2;`. The pointer is
  then read only once, without a local for it.
- A flag test `!(x & FLAG)` comes out as `((x ^ FLAG) & FLAG)`, `(x & FLAG) == 0` does not. There is no exclusive or in the source.
- `x >= 0` comes out as `~x >> 31`, so `(~dy >> 31) & 4` is `dy >= 0 ? 4 : 0`.
- `a + b * -7` differs from `a - b * 7`. Where several offsets stand together (`pressEnd + perFrame * -10`, `* -7`, `* 5`), all of them
  have their sign in the constant.
- `x = (x & 0xFFF) | (2 << 12)` was `x &= 0xFFF; x |= 2 << 12;`: with a longer way to `x` (`mario->child->timing`) both values are
  stored, otherwise the compiler drops the first one.
- A value that is stored in both branches of an `if` through the same address is a conditional expression:
  `obj->work[0] = curve > 1 ? curve : curve < 0 ? -curve : 2;`. Do not add a pointer for it.
- The other way around: a conditional expression whose result needs a cast, `(u16)((a > b ? a - b : a < b ? b - a : 0) >> 8)`, was an
  `if`/`else` chain that sets a narrow variable.
- A pointer that seems to be needed to read a field (`s16 *p = &obj->x; now = *p;`) mostly means that a local, or the field, has
  the wrong type.
- Declare variables where they get their value. The order of the declarations decides which of two equally
  important variables gets a register first, and a variable that is declared in the block of a branch or in the head of a `for` is
  another one than the same name in the next block.
- One variable used for two values, or two variables: the result of the second value lands in the register of the first or it
  does not.
- A range is two comparisons, not a subtraction: `angle > 0 && angle < 0x5800` becomes `(u16)(angle - 1) <= 0x57FE` by itself.
- `x / 256` and `x >> 8` differ for negative numbers; the original divides its 24.8 fixed-point numbers. Halves are `/ 2`.
- The terms of a sum keep their order, a constant in the middle as well. `hi - lo + 1` and `hi + 1 - lo` differ.
- `x * 4` and `x << 2` differ only inside a longer product: `((a * b) << 2) * c` keeps its order, `a * b * 4 * c` is put together
  anew.
- Constants are folded wherever they stand, so names and enums of constants never change the code: `16 * ONE_PIXEL` is a number,
  `x < 256` the same as `x <= 255`. `x <= -1` stays different from `x < 0`.
- `cond ? A : B` with two constants loads the one for "false", tests, and adds the difference. If the constants come out the
  other way around, the condition was negated.
- `c ? x & A : x & B` for a button that depends on something matches where `x & (c ? A : B)` does not.

## Loops

- `-funroll-loops`: a loop with a constant count shows up as copies of its body, one with a variable count as four copies with a
  jump into the middle. Write the plain loop, never unroll by hand. Entry-by-entry code is usually a `for` over an array.
- A loop whose counter the compiler cannot analyze is not unrolled: `u8 i` stays one body, `s32 i` becomes copies. The same for a
  counter that only counts in the body.
- A counter that runs down to 0 and is not used in the body is a loop that counts up, reversed by the compiler.
- `for (s32 i = 0; …)` declares a counter of its own for every loop, which gets another register than one counter for the
  whole function.
- A constant that is used once per pass is moved in front of a short loop and stays inside a long one.
- Pointers and values that the original holds in registers over a loop are mostly found by the compiler: write them out where
  they are used first.

## Branches

- `switch` with neighboring cases compares with the outer bounds, an `if` chain does not; with enough cases it becomes a jump
  table. Nested `if`s that will not match are often a `switch`.
- The same last statement in both branches is written out twice; the compiler merges it. It does not merge a whole block with
  branches of its own.
- `default: return x;` in a `switch` and leaving it for a `return x;` behind it are merged differently with the other cases.
- One condition with `&&` and a chain of `if (…) break;` or `if (…) return;` differ. Search loops are often
  `for (…; p != NULL; p = p->next)` with a `break` and a `continue` in the body.
- A `return` of the same value at the end of every branch may have been one `if` around the whole body with one `return` behind it.
- A load whose result nobody uses is what is left of an `if` that only set a variable nobody reads (`last` in
  `fuzzbush_throw_release`): the compiler removes the variable late, and the code around it was already divided there.
- A handful of `goto`s are left, each tried against every structured form that came to mind:
  - `tile_draw_rle_rows`: the addresses it calls through are loaded again for every run. The compiler moves such constants
    in front of any loop it knows, so it saw no loop there, only jumps.
  - `place_layer_tile`: the search for the palette is left from each of its unrolled copies straight to the end. With a `break`
    and a test of the counter, or as a function of its own, half of the function comes out differently.
  - `TextLayer::update`: every letter that draws nothing jumps back to the one reading of the next letter. `for (;;)` with
    `continue` moves that reading.
  - `cmd_change_goods`: one jump into the end of another branch, where the arguments are read again.
- The order of the functions in the ROM is evidence too (see the files compiled with `-O3`): an unused start value,
  `s32 chance = 0;`, can leave the code of a function as it is and still change its place in the file.

## Classes

- The pointer to the table of virtual functions follows the members of the class that introduces the first virtual function.
- The table lies where the file with the first virtual function that is not inline ends up.
- `delete this` in the function that steps an object is common: the object ends itself. When the class has a small
  destructor in the same file, its code stands there.
- `new (heap, tag, …) T(…)` works out the address of the member it is assigned to before the call. A plain function that
  returns the object does so after it.
- A member that is an object is made and destroyed by the class around it; nothing of that is in the source.

## Variables and tables

- A C++ file has its variables without a value in `.bss`, in the order of the source. In C the linker places them
  (`tools/commons.py`), unless they are `static`.
- Tables that are `const` go to `.rodata`, all others to `.data`, each in the order of the source. In `.rodata` the tables of the file
  come first and then the strings of its functions.
- A table that is `static` inside a function lies in `.data` too, between the tables above the function and those below it.
  That is how the start values of the 298 effects came to light: they lie in the ROM in the order of the functions, one small list
  for each. `static s32 start[] = { 440, 18 };` in the function gives exactly that.
- The tables of a file begin at a multiple of 4. If the next table of another file does not, the two files were one
  (`link_draw.c` and `link_menu.c` in `src/mario_bros`), and so they were if the ROM has their tables mixed (`player_tables.c`).
- The values show wrong types. Five functions seemed to change `onHit` of an `Actor`; their table said that they get an `ActorPart`, where
  the same place is `body.state`. All routines of attacks stand in one table, so they all return `bool`.
- A table can be initialized only if its structure has no base class.

## Registers

- How registers are given out: first the variables that live in one block only, then all others in the order of
  `log2(uses) * uses / length of life`. Two variables with nearly the same value change places with one instruction more or
  less, even at a far end of the function. So a difference in registers alone may have its cause anywhere: look at the
  types and at the calls first.
- A constant that is loaded again in front of every use was set in an earlier block and found no register of its own.
- A register that is read on a path that never set it is an uninitialized variable in the original.
- Nothing uses r0 after a call until the end of the function: the function is declared with a result but has no `return`.
- An argument that seems to be passed although the function does not take it is what happens to be in the register.
- A local array that nothing uses still gets space on the stack (`virus_wander` in `src/field/enemies/laser_snifit_virus.cpp`).

## Things with a form of their own

- Routines that are copied to fast RAM are called as `base + (routine - start of the block)`: `DIV`, `MOD` and `MEM_COPY` in
  `include/system/ram_routines.h`.
- `bl memcpy` with a constant size is a `memcpy` in a file compiled with `-fno-builtin`: the first line of such a file is
  `/* agbcc: -fno-builtin */` (`tools/agbcc.py`). An assignment of a struct becomes `ldmia`/`stmia`.
- `bl _call_via_rN` is a call through a function pointer, `__divsi3`, `__modsi3` and the like are `/` and `%`, `__muldf3` and friends
  `double` arithmetic, `__muldi3` and `__lshrdi3` `long long`.

## When a function resists

- **Ask the compiler.** `-da` lets GCC write a dump after every pass. `.lreg` and `.greg` say which register each variable got, which it
  would have preferred and which others it conflicts with. In a function that differs only in its registers, this shows what
  the original had: one variable more or less, or the operands of a sum in the other order.
- **The order of the factors counts.** `a * cos - b * sin` and `cos * a - sin * b` are the same number, but not the same registers.
  Four effects with three rotations only match when `MODEL_ROTATE` has its factors in the right order, all others with both.
- **A variable too many.** `bro_attack_hit` keeps the stache with the badge for luck in a second variable, `badgeStache`, until the
  comparison at its end. Without it two registers change places.
